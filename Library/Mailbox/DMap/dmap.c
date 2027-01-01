/*
 * dmap.c -- after dmapCode.asm: a map of 32-bit tokens to drivers.  The
 * map looks for the drivers of its token (the GeodeToken of the geodes: the
 * chars and the manufacturer) in a subdirectory of SP_SYSTEM; the driver's
 * own token and attribute word are the two fields after its DriverInfoStruct
 * (DMapDriverInfo); the map keeps its entries and loads a driver by its
 * token.
 *
 * Differences to the asm: the maps are tables in memory (the asm kept them
 * in VM blocks of the admin file, rebuilt at every start: DMapInit marks all
 * drivers not loaded); the handle is a small number; a driver's token and
 * attributes are read by loading it, as the asm did for the files of an XIP
 * image (the ELF or DXE3 of a host has no DriverTable to read from the
 * file); the callbacks are function pointers, not library entry numbers;
 * the question about a missing driver is a hook (dmapErrorQuery).
 */
#include "mailboxInt.h"
#include <Ansi/string.h>

#define DMAP_MAX_MAPS	8

typedef struct {
    dword	DME_token;
    word	DME_attrs;
    GeodeHandle	DME_handle;		/* loaded driver, 0 if not */
    char	DME_name[FILE_LONGNAME_BUFFER_SIZE];
} DriverMapEntry;

typedef struct {
    dword		DMC_token;
    DMapLoadCallback	*DMC_routine;
    word		DMC_cx, DMC_dx;
} DriverMapCallback;

typedef struct _DriverMapErrMsg {
    struct _DriverMapErrMsg *DMEM_next;
    dword		DMEM_token;
    char		*DMEM_msg;
} DriverMapErrMsg;

typedef struct {
    Boolean		DMH_used;
    GeodeToken		DMH_token;
    word		DMH_major, DMH_minor;
    DMapInitRoutine	*DMH_init;
    DriverMapEntry	*DMH_entries;
    word		DMH_count;
    DriverMapCallback	*DMH_callbacks;
    word		DMH_callbackCount;
    DriverMapErrMsg	*DMH_errMsgs;
    Boolean		DMH_dirChanged;
    Boolean		DMH_autoDetect;
    char		DMH_sysPath[FILE_LONGNAME_BUFFER_SIZE];
} DriverMap;

static DriverMap maps[DMAP_MAX_MAPS];
static SemaphoreHandle mapSem;
DMapErrorQuery *dmapErrorQuery;

static void PMaps(void)
{
    if (!mapSem)
	mapSem = ThreadAllocSem(1);
    ThreadPSem(mapSem);
}

static void VMaps(void)
{
    ThreadVSem(mapSem);
}

static DriverMap *DMapOf(DMapHandle h)
{
    EC_ERROR_IF(!h || h > DMAP_MAX_MAPS || !maps[h - 1].DMH_used,
		INVALID_DMAP_HANDLE);
    return &maps[h - 1];
}

/* DMapAlloc: a map for the drivers of `token' in SP_SYSTEM/subdir */
DMapHandle DMapAlloc(const GeodeToken *token, const char *subdir,
		     word protoMajor, word protoMinor, DMapInitRoutine *init,
		     byte flags)
{
    word i;
    DriverMap *m = NULL;

    PMaps();
    for (i = 0; i < DMAP_MAX_MAPS; i++)
	if (!maps[i].DMH_used) {
	    m = &maps[i];
	    break;
	}
    EC_ERROR_IF(!m, DMAP_TOO_MANY_MAPS);
    memset(m, 0, sizeof(*m));
    m->DMH_used = TRUE;
    m->DMH_token = *token;
    m->DMH_major = protoMajor;
    m->DMH_minor = protoMinor;
    m->DMH_init = init;
    m->DMH_autoDetect = (flags & DMAPF_AUTO_DETECT) != 0;
    strncpy(m->DMH_sysPath, subdir, sizeof(m->DMH_sysPath) - 1);
    m->DMH_dirChanged = TRUE;
    VMaps();
    DMapMarkDirChanged(i + 1);
    return i + 1;
}

/* DMapInit: a new session: no driver is loaded; look again */
void DMapInit(DMapHandle map)
{
    DriverMap *m;
    word i;

    PMaps();
    m = DMapOf(map);
    for (i = 0; i < m->DMH_count; i++)
	m->DMH_entries[i].DME_handle = 0;
    VMaps();
    DMapMarkDirChanged(map);
}


/* the entry of the token, or NULL */
static DriverMapEntry *SearchMap(DriverMap *m, dword token)
{
    word i;

    for (i = 0; i < m->DMH_count; i++)
	if (m->DMH_entries[i].DME_token == token)
	    return &m->DMH_entries[i];
    return NULL;
}

static Boolean HaveName(DriverMap *m, const char *name)
{
    word i;

    for (i = 0; i < m->DMH_count; i++)
	if (!strcmp(m->DMH_entries[i].DME_name, name))
	    return TRUE;
    return FALSE;
}

/*
 * AddDriver: the driver of the file `name' to the map, if its token and
 * attributes can be read (it is loaded to read them, and freed).  The
 * map's init routine is called (the current directory is the drivers').
 */
static void AddDriver(DMapHandle h, DriverMap *m, const char *name)
{
    GeodeHandle gh;
    GeodeLoadError err;
    DMapDriverInfo *info;
    DriverMapEntry *e, *grown;
    DMapInitRoutine *init;

    gh = GeodeUseDriver(name, m->DMH_major, m->DMH_minor, &err);
    EC_WARNING_IF(!gh, COULD_NOT_LOAD_DRIVER_FROM_XIP_IMAGE);
    if (!gh)
	return;
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    grown = MBRealloc(m->DMH_entries, (m->DMH_count + 1) * sizeof(*grown));
    if (!grown) {
	GeodeFreeDriver(gh);
	return;
    }
    m->DMH_entries = grown;
    e = &grown[m->DMH_count++];
    e->DME_token = info->DMDI_token;
    e->DME_attrs = info->DMDI_attrs;
    e->DME_handle = 0;
    strncpy(e->DME_name, name, sizeof(e->DME_name) - 1);
    e->DME_name[sizeof(e->DME_name) - 1] = '\0';
    GeodeFreeDriver(gh);
    init = m->DMH_init;
    if (init) {
	char copy[FILE_LONGNAME_BUFFER_SIZE];
	dword token = e->DME_token;

	strcpy(copy, e->DME_name);
	VMaps();
	init(copy, token, h);
	PMaps();
    }
}

/*
 * EnumForDriver: look in the driver directory for geodes of the map's token
 * that are not in the map yet, and add them.  TRUE: the token is in the
 * map now.  (The directory is left as it is found: no "changed" flag is
 * left when nothing was found for this token, so a later call looks again
 * only when the directory changes.)
 */
static Boolean EnumForDriver(DMapHandle h, DriverMap *m, dword token)
{
    FileEnumParams params;
    FileExtAttrDesc match[2], ret[2];
    MemHandle names;
    word notFit = 0, count, i;
    char *list;

    if (!m->DMH_dirChanged)
	return FALSE;
    memset(&params, 0, sizeof(params));
    match[0].FEAD_attr = FEA_TOKEN;
    match[0].FEAD_value = &m->DMH_token;
    match[0].FEAD_size = sizeof(GeodeToken);
    match[1].FEAD_attr = FEA_END_OF_LIST;
    ret[0].FEAD_attr = FEA_NAME;
    ret[0].FEAD_value = (void *) 0;
    ret[0].FEAD_size = FILE_LONGNAME_BUFFER_SIZE;
    ret[1].FEAD_attr = FEA_END_OF_LIST;
    params.FEP_searchFlags = FESF_GEOS_EXECS;
    params.FEP_returnAttrs = ret;
    params.FEP_returnSize = FILE_LONGNAME_BUFFER_SIZE;
    params.FEP_matchAttrs = match;
    params.FEP_bufSize = FE_BUFSIZE_UNLIMITED;
    count = FileEnum(&params, &names, &notFit);
    if (!count) {
	m->DMH_dirChanged = FALSE;
	return FALSE;
    }
    list = MemLock(names);
    for (i = 0; i < count; i++) {
	char *name = list + i * FILE_LONGNAME_BUFFER_SIZE;

	if (!HaveName(m, name))
	    AddDriver(h, m, name);
    }
    MemFree(names);
    if (SearchMap(m, token))
	return TRUE;
    m->DMH_dirChanged = FALSE;
    return FALSE;
}

/*
 * FindDriverLow: the entry of the token; the current directory is changed
 * to the drivers' (FilePushDir; the caller pops).  NULL: no such driver
 * or the directory is not there.
 */
static DriverMapEntry *FindDriverLow(DMapHandle h, DriverMap *m, dword token)
{
    DriverMapEntry *e;

    FileSetStandardPath(SP_SYSTEM);
    if (!FileSetCurrentPath(0, m->DMH_sysPath))
	return NULL;
    e = SearchMap(m, token);
    if (e)
	return e;
    if (EnumForDriver(h, m, token))
	return SearchMap(m, token);
    return NULL;
}

/* DMapMarkDirChanged: a driver may have come; look now if auto-detecting */
void DMapMarkDirChanged(DMapHandle map)
{
    DriverMap *m;

    PMaps();
    m = DMapOf(map);
    m->DMH_dirChanged = TRUE;
    if (m->DMH_autoDetect) {
	FilePushDir();
	(void) FindDriverLow(map, m, 0);
	FilePopDir();
    }
    VMaps();
}

Boolean DMapCheckExists(DMapHandle map, dword token)
{
    DriverMap *m;
    DriverMapEntry *e;

    PMaps();
    m = DMapOf(map);
    FilePushDir();
    e = FindDriverLow(map, m, token);
    FilePopDir();
    VMaps();
    return e != NULL;
}

/* UseCustomError: the driver's message, and the user's answer: try again */
static Boolean UseCustomError(DriverMap *m, dword token)
{
    DriverMapErrMsg *em;
    char message[200];

    for (em = m->DMH_errMsgs; em; em = em->DMEM_next)
	if (em->DMEM_token == token)
	    break;
    if (!em || !dmapErrorQuery)
	return FALSE;
    strncpy(message, em->DMEM_msg, sizeof(message) - 1);
    message[sizeof(message) - 1] = '\0';
    VMaps();
    {
	Boolean again = dmapErrorQuery(message);

	PMaps();
	return again;
    }
}

/*
 * CallLoadCallbacks: the callbacks registered for the token, after its
 * load.  A callback that returns FALSE is done and goes; TRUE: it is called
 * again at the next load.
 */
static void CallLoadCallbacks(DriverMap *m, dword token, GeodeHandle gh)
{
    word i = 0;

    while (i < m->DMH_callbackCount) {
	DriverMapCallback cb = m->DMH_callbacks[i];
	Boolean again;

	if (cb.DMC_token != token) {
	    i++;
	    continue;
	}
	VMaps();
	again = cb.DMC_routine(cb.DMC_cx, cb.DMC_dx, gh);
	PMaps();
	/* the table may have changed while it was unlocked */
	if (i < m->DMH_callbackCount && m->DMH_callbacks[i].DMC_token == token &&
	    m->DMH_callbacks[i].DMC_routine == cb.DMC_routine) {
	    if (!again) {
		memmove(&m->DMH_callbacks[i], &m->DMH_callbacks[i + 1],
			(m->DMH_callbackCount - i - 1) * sizeof(cb));
		m->DMH_callbackCount--;
		continue;
	    }
	}
	i++;
    }
}
/* DMapLoad: TRUE: could not (the error), FALSE: *driver is the handle */
Boolean DMapLoad(DMapHandle map, dword token, GeodeLoadError *error,
		 GeodeHandle *driver)
{
    DriverMap *m;
    DriverMapEntry *e;
    GeodeHandle gh;
    GeodeLoadError err;
    Boolean failed = FALSE;

    PMaps();
    m = DMapOf(map);
    FilePushDir();
    e = FindDriverLow(map, m, token);
    if (!e) {
	*error = GLE_FILE_NOT_FOUND;
	failed = TRUE;
    } else {
	for (;;) {
	    char name[FILE_LONGNAME_BUFFER_SIZE];

	    strcpy(name, e->DME_name);
	    gh = GeodeUseDriver(name, m->DMH_major, m->DMH_minor, &err);
	    if (gh)
		break;
	    *error = err;
	    failed = TRUE;
	    if (err != GLE_FILE_NOT_FOUND || !UseCustomError(m, token))
		break;
	    failed = FALSE;
	    /* the table may have moved while the dialog was up */
	    e = SearchMap(m, token);
	    if (!e) {
		*error = GLE_FILE_NOT_FOUND;
		failed = TRUE;
		break;
	    }
	}
	if (!failed) {
	    e = SearchMap(m, token);
	    if (e)
		e->DME_handle = gh;
	    *driver = gh;
	    CallLoadCallbacks(m, token, gh);
	}
    }
    FilePopDir();
    VMaps();
    return failed;
}

Boolean DMapGetAttributes(DMapHandle map, dword token, word *attrs)
{
    DriverMap *m;
    DriverMapEntry *e;
    Boolean found;

    PMaps();
    m = DMapOf(map);
    FilePushDir();
    e = FindDriverLow(map, m, token);
    found = e != NULL;
    if (e)
	*attrs = e->DME_attrs;
    FilePopDir();
    VMaps();
    return !found;
}

/* the handle of a driver that is loaded; 0: no such driver, not loaded */
GeodeHandle DMapGetDriverHandle(DMapHandle map, dword token)
{
    DriverMap *m;
    DriverMapEntry *e;
    GeodeHandle gh = 0;

    PMaps();
    m = DMapOf(map);
    e = SearchMap(m, token);
    if (e)
	gh = e->DME_handle;
    VMaps();
    return gh;
}

/* DMapUnload: TRUE: the driver exited (the last reference) */
Boolean DMapUnload(DMapHandle map, dword token)
{
    DriverMap *m;
    DriverMapEntry *e;
    GeodeHandle gh;
    Boolean exited = FALSE;

    PMaps();
    m = DMapOf(map);
    e = SearchMap(m, token);
    EC_ERROR_IF(!e || !e->DME_handle, DMAP_UNLOAD_NOT_LOADED);
    gh = e->DME_handle;
    VMaps();
    {
	word refs = GeodeGetInfo(gh, GGIT_GEODE_REF_COUNT, NULL);

	exited = refs <= 1;
	GeodeFreeDriver(gh);
    }
    PMaps();
    e = SearchMap(m, token);
    if (e && exited)
	e->DME_handle = 0;
    VMaps();
    return exited;
}

/* DMapGetAllTokens: a chunk array of the tokens in the (locked) block */
ChunkHandle DMapGetAllTokens(MemHandle block, DMapHandle map)
{
    DriverMap *m;
    ChunkHandle ch;
    word i;
    dword *p;

    ch = ChunkArrayCreate(block, sizeof(dword), 0, 0);
    PMaps();
    m = DMapOf(map);
    for (i = 0; i < m->DMH_count; i++) {
	p = ChunkArrayAppend(ConstructOptr(block, ch), 0);
	memcpy(p, &m->DMH_entries[i].DME_token, sizeof(dword));
    }
    VMaps();
    return ch;
}

void DMapRegisterLoadCallback(DMapHandle map, dword token,
			      DMapLoadCallback *callback, word cx, word dx)
{
    DriverMap *m;
    DriverMapCallback *grown;

    PMaps();
    m = DMapOf(map);
    grown = MBRealloc(m->DMH_callbacks,
		    (m->DMH_callbackCount + 1) * sizeof(*grown));
    EC_ERROR_IF(!grown, MAILBOX_OUT_OF_MEMORY);
    m->DMH_callbacks = grown;
    grown[m->DMH_callbackCount].DMC_token = token;
    grown[m->DMH_callbackCount].DMC_routine = callback;
    grown[m->DMH_callbackCount].DMC_cx = cx;
    grown[m->DMH_callbackCount].DMC_dx = dx;
    m->DMH_callbackCount++;
    VMaps();
}

/* DMapStoreErrorMsg: the message of the driver (a fatal error in EC if
 * the map does not know the driver); one message for a driver */
void DMapStoreErrorMsg(DMapHandle map, dword token, const char *message)
{
    DriverMap *m;
    DriverMapErrMsg *em, **link;

    PMaps();
    m = DMapOf(map);
    EC_ERROR_IF(!SearchMap(m, token), CANNOT_REGISTER_ERROR_FOR_UNKNOWN_DRIVER);
    for (link = &m->DMH_errMsgs; *link; link = &(*link)->DMEM_next)
	if ((*link)->DMEM_token == token) {
	    em = *link;
	    *link = em->DMEM_next;
	    MBFree(em->DMEM_msg);
	    MBFree(em);
	    break;
	}
    em = MBAlloc(sizeof(*em));
    EC_ERROR_IF(!em, MAILBOX_OUT_OF_MEMORY);
    em->DMEM_token = token;
    em->DMEM_msg = MBAlloc(strlen(message) + 1);
    EC_ERROR_IF(!em->DMEM_msg, MAILBOX_OUT_OF_MEMORY);
    strcpy(em->DMEM_msg, message);
    em->DMEM_next = m->DMH_errMsgs;
    m->DMH_errMsgs = em;
    VMaps();
}

/*
 * DMapFileChange: a file change under the notification of the Utils
 * layer: a new file in a driver directory, or a new standard path
 * directory that has SP_SYSTEM above it.  (The asm compared the
 * FilePathIDs of the directory; the directory of a map is the one name
 * under SP_SYSTEM, so any creation or added standard path marks every map.)
 */
void DMapFileChange(word changeType, DiskHandle disk, dword id)
{
    word i;

    (void) disk;
    (void) id;
    (void) changeType;
    for (i = 0; i < DMAP_MAX_MAPS; i++)
	if (maps[i].DMH_used)
	    DMapMarkDirChanged(i + 1);
}
