/*
 * inboxAppToken.c -- after inboxAppToken.asm: the applications the
 * messages in the inbox are for.  The token block of the admin file has
 * two chunk arrays: an element array of InboxAppData (the token, flags,
 * the name as an element of the second array, or for an alias the element
 * of the real application's token; one reference for each message and one
 * for each application the system has told us of) and the name array.
 * An alias token has the manufacturer ID_GENERIC (the token of a document
 * class an application has registered for); IACP tells which application
 * serves it.  The name of an application is found when it is first asked
 * for (IACPLocateServer), once: a failure is remembered in
 * IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN until a new application is installed.
 *
 * The tree of the directories of the application paths (IATRebuildDirTree,
 * InboxNotifyFileChange) is a flat table of IDs: a new application in one of
 * them gives the tokens that were not found another try (ABI.md 13it).
 * _NO_UNKNOWN_APPS_ALLOWED and _ALWAYS_DELIVER_WHEN_FOREGROUND are FALSE.
 */
#include <string.h>
#include "mailboxInt.h"

GeodeToken inboxFocusApp;
word inboxNumFirstClassMessages;

/* the token block, locked: its array of applications */
static optr IATLock(MemHandle *mh)
{
    LMemBlockHeader *h = VMLock(MailboxGetAdminFile(), AdminGetAppTokens(), mh);

    return ConstructOptr(*mh, h->LMBH_offset);
}

static optr IATNames(optr arr)
{
    return ConstructOptr(OptrToHandle(arr), OptrToChunk(arr) + 2);
}

static void IATUnlock(MemHandle mh, Boolean dirty)
{
    if (dirty)
	VMDirty(mh);
    VMUnlock(mh);
}

static InboxAppData *IATElement(optr arr, word element)
{
    return ChunkArrayElementToPtr(arr, element, NULL);
}

static Boolean IATSameToken(const GeodeToken *a, const GeodeToken *b)
{
    return !memcmp(a, b, sizeof(GeodeToken));
}

static word IATRefCount(const InboxAppData *d)
{
    return d->IAD_meta.REH_refCount.WAAH_low |
	   ((word) (byte) d->IAD_meta.REH_refCount.WAAH_high << 16);
}

typedef struct {
    const GeodeToken	*token;
    word		element;
    word		count;
} FindData;

static Boolean FindCallback(void *element, void *data)
{
    FindData *f = data;
    InboxAppData *d = element;

    if (d->IAD_meta.REH_refCount.WAAH_high != EA_FREE_ELEMENT &&
	IATSameToken(&d->IAD_token, f->token)) {
	f->element = f->count;
	return TRUE;
    }
    f->count++;
    return FALSE;
}

/* IATFindInLocked: the element of the token (arr is locked) */
static Boolean IATFindInLocked(optr arr, const GeodeToken *token, word *element)
{
    FindData f;

    f.token = token;
    f.element = CA_NULL_ELEMENT;
    f.count = 0;
    ChunkArrayEnum(arr, &f, FindCallback);
    *element = f.element;
    return f.element != CA_NULL_ELEMENT;
}

Boolean IATFindTokenInArray(const GeodeToken *token, word *element)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    Boolean found = IATFindInLocked(arr, token, element);

    IATUnlock(mh, FALSE);
    return found;
}

static Boolean MatchTokenInIAD(void *toAdd, void *fromArray, dword value)
{
    (void) value;
    return IATSameToken(&((InboxAppData *) toAdd)->IAD_token,
			&((InboxAppData *) fromArray)->IAD_token);
}

/* IATAddInLocked: the element of the token with one reference more than it
 * had (made if there was none); TRUE if made */
Boolean IATAddInLocked(optr arr, const GeodeToken *token, byte flags,
			word *element)
{
    InboxAppData iad;

    memset(&iad, 0, sizeof(iad));
    iad.IAD_flags = flags;
    iad.IAD_token = *token;
    iad.IAD_nameRef = IAD_UNKNOWN;
    if (IATFindInLocked(arr, token, element)) {
	ElementArrayAddReference(arr, *element);
	return FALSE;
    }
    *element = ElementArrayAddElement(arr, &iad, 0, MatchTokenInIAD);
    return TRUE;
}

/* IATEnsureTokenExists: the application has an element, with the references
 * it had (a new one has the reference we keep) */
word IATEnsureTokenExists(const GeodeToken *token)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    word element;

    if (!IATAddInLocked(arr, token,
			token->GT_manufID == MANUFACTURER_ID_GENERIC ?
			IAF_IS_ALIAS : 0, &element))
	ElementArrayRemoveReference(arr, element, 0, NULL);
    IATUnlock(mh, TRUE);
    return element;
}

/* a message is for the application of the token (its IAD is made if it
 * has none); returns the references that the application has now */
word IATAddReference(const GeodeToken *token, byte *flags, word *element,
		     Boolean *newOne)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    InboxAppData *d;
    word refs;

    *newOne = IATAddInLocked(arr, token,
			     token->GT_manufID == MANUFACTURER_ID_GENERIC ?
			     IAF_IS_ALIAS : 0, element);
    if (*newOne)
	ElementArrayAddReference(arr, *element);	/* ours, with the message's */
    d = IATElement(arr, *element);
    *flags = d->IAD_flags;
    refs = IATRefCount(d);
    IATUnlock(mh, TRUE);
    return refs;
}

/* what a message sent to an alias is for, if the alias is known: the real
 * token (TRUE) */
Boolean IATResolveAlias(word element, GeodeToken *real)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    InboxAppData *d = IATElement(arr, element);
    Boolean yes = FALSE;

    if ((d->IAD_flags & IAF_IS_ALIAS) && d->IAD_nameRef != IAD_UNKNOWN) {
	*real = IATElement(arr, d->IAD_nameRef)->IAD_token;
	yes = TRUE;
    }
    IATUnlock(mh, FALSE);
    return yes;
}

/* alb.goh's AppInstanceReference (a goh cannot be included from C) */
typedef struct {
    PathName		fileName;
    FileLongName	stateFile;
    DiskHandle		diskHandle;
} MBAppInstanceRef;

extern MemHandle InboxLocateServer(const GeodeToken *token);

typedef struct {
    const GeodeToken	*alias;
    const GeodeToken	*real;
} RemapData;

/* a message for the alias: for the real application now */
static Boolean RemapCallback(VMFileHandle file, DBGroupAndItem item,
			     void *data)
{
    RemapData *r = data;
    optr ref;
    MailboxMessageDesc *d = MessageLock(item, &ref);
    GeodeToken dest;
    Boolean mine;

    (void) file;
    memcpy(&dest.GT_chars, d->MMD_destAppChars, 4);
    dest.GT_manufID = d->MMD_destAppManuf;
    mine = IATSameToken(&dest, r->alias);
    MessageUnlock(ref);
    if (mine)
	InboxRetargetMessage(item, r->real);
    return FALSE;
}

/*
 * IATUpdateTokenInArray: find the name of the application (or the real
 * application of an alias) if it is not known; TRUE if the list of the
 * applications has to be built again: the application has messages, its
 * name is shown.
 */
Boolean IATUpdateTokenInArray(word element)
{
    MemHandle mh, air;
    optr arr = IATLock(&mh);
    InboxAppData *d = IATElement(arr, element);
    Boolean rebuild = FALSE, isAlias;
    GeodeToken token, real;
    PathName path;
    DiskHandle disk;
    word target = element;

    if (d->IAD_nameRef != IAD_UNKNOWN ||
	(d->IAD_flags & IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN)) {
	IATUnlock(mh, FALSE);
	return FALSE;
    }
    token = d->IAD_token;
    isAlias = (d->IAD_flags & IAF_IS_ALIAS) != 0;
    air = InboxLocateServer(&token);
    if (!air) {
	d->IAD_flags |= IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN;
	IATUnlock(mh, TRUE);
	return FALSE;
    }
    {
	MBAppInstanceRef *r = MemLock(air);

	strcpy(path, r->fileName);
	disk = r->diskHandle;
	MemFree(air);
    }
    if (isAlias) {
	word realElement;
	Boolean failed;

	FilePushDir();
	FileSetCurrentPath(disk, "\\");
	failed = FileGetPathExtAttributes(path, FEA_TOKEN, &real,
					  sizeof(real)) != 0;
	FilePopDir();
	d = IATElement(arr, element);
	if (failed) {
	    d->IAD_flags |= IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN;
	    IATUnlock(mh, TRUE);
	    return FALSE;
	}
	if (!IATAddInLocked(arr, &real, 0, &realElement))
	    ElementArrayRemoveReference(arr, realElement, 0, NULL);
	d = IATElement(arr, element);
	d->IAD_nameRef = realElement;
	target = realElement;
	if (IATRefCount(d) > 1) {
	    RemapData rd;

	    rd.alias = &token;
	    rd.real = &real;
	    VMDirty(mh);
	    DBQEnum(MailboxGetAdminFile(), AdminGetInbox(), RemapCallback, &rd);
	    rebuild = TRUE;
	}
    }
    d = IATElement(arr, target);
    if (d->IAD_nameRef == IAD_UNKNOWN) {
	const char *file = UtilLocateFilenameInPathname(path, NULL);
	word n = NameArrayAdd(IATNames(arr), file, (word) strlen(file), 0,
			      NULL);

	d = IATElement(arr, target);
	d->IAD_nameRef = n;
	if (IATRefCount(d) > 1)
	    rebuild = TRUE;
    }
    IATUnlock(mh, TRUE);
    return rebuild;
}

/*
 * IATGetAppName: the name of the application (of the real one for an
 * alias); FALSE if it is not known (the caller shows "unknown")
 */
Boolean IATGetAppName(const GeodeToken *token, char *name, word size)
{
    MemHandle mh;
    optr arr;
    word element;
    Boolean ok = FALSE;
    int tries;

    if (!IATFindTokenInArray(token, &element))
	return FALSE;
    for (tries = 0; tries < 2; tries++) {
	InboxAppData *d;
	word ref;

	arr = IATLock(&mh);
	d = IATElement(arr, element);
	ref = d->IAD_nameRef;
	if (ref != IAD_UNKNOWN && (d->IAD_flags & IAF_IS_ALIAS)) {
	    element = ref;	/* the real application's element */
	    d = IATElement(arr, element);
	    ref = d->IAD_nameRef;
	}
	if (ref != IAD_UNKNOWN) {
	    word len = 0;
	    NameArrayElement *n = ChunkArrayElementToPtr(IATNames(arr), ref,
							 &len);
	    word chars = (word) (len - sizeof(NameArrayElement));

	    if (chars >= size)
		chars = size - 1;
	    memcpy(name, (char *) n + sizeof(NameArrayElement), chars);
	    name[chars] = 0;
	    ok = TRUE;
	}
	IATUnlock(mh, FALSE);
	if (ok)
	    break;
	if (tries == 0 && IATUpdateTokenInArray(element))
	    IRSendRebuild();
    }
    return ok;
}

/* ---------------------------------------------------------------------
 * the system's notifications (Main dispatches them): the application
 * ---------------------------------------------------------------------*/

static void TokenFromWords(GeodeToken *t, dword bx, dword cx, dword dx)
{
    word w;

    w = (word) bx;
    memcpy(&t->GT_chars[0], &w, 2);
    w = (word) cx;
    memcpy(&t->GT_chars[2], &w, 2);
    t->GT_manufID = (ManufacturerID) dx;
}

void InboxNotifyNewIACPBinding(dword ax, dword bx, dword cx, dword dx)
{
    GeodeToken t;
    word element;
    MemHandle mh;
    optr arr;
    InboxAppData *d;

    (void) ax;
    TokenFromWords(&t, bx, cx, dx);
    if (t.GT_manufID != MANUFACTURER_ID_GENERIC)
	return;
    element = IATEnsureTokenExists(&t);
    arr = IATLock(&mh);
    d = IATElement(arr, element);
    d->IAD_flags = IAF_IS_ALIAS;
    d->IAD_nameRef = IAD_UNKNOWN;
    IATUnlock(mh, TRUE);
    if (IATUpdateTokenInArray(element))
	IRSendRebuild();
    UtilUpdateAdminFile();
}

void InboxNotifyRemoveIACPBinding(dword ax, dword bx, dword cx, dword dx)
{
    GeodeToken t;
    word element;

    (void) ax;
    TokenFromWords(&t, bx, cx, dx);
    if (IATFindTokenInArray(&t, &element)) {
	MemHandle mh;
	optr arr = IATLock(&mh);

	IATElement(arr, element)->IAD_nameRef = IAD_UNKNOWN;
	IATUnlock(mh, TRUE);
	UtilUpdateAdminFile();
    }
}

/* InboxNotifyAppLoaded: the user interacts with the application: if it has
 * messages, its panel is shown; "do not ask" applications are not queried
 * for messages while they are in the foreground */
void InboxNotifyAppLoaded(dword ax, dword bx, dword cx, dword dx)
{
    GeodeToken t;
    word element, refs;
    byte flags = (byte) (ax >> 8);

    if ((ax & 0xff) != IACPSM_USER_INTERACTIBLE)
	return;
    TokenFromWords(&t, bx, cx, dx);
    if (!(flags & IACPSF_MAILBOX_DONT_NOTIFY_USER)) {
	MemHandle mh;
	optr arr = IATLock(&mh);

	if (IATFindInLocked(arr, &t, &element))
	    refs = IATRefCount(IATElement(arr, element));
	else
	    refs = 1;
	IATUnlock(mh, FALSE);
    } else {
	MemHandle mh;
	optr arr = IATLock(&mh);
	InboxAppData *d;

	if (!IATAddInLocked(arr, &t, 0, &element))
	    ElementArrayRemoveReference(arr, element, 0, NULL);
	d = IATElement(arr, element);
	d->IAD_flags |= IAF_DONT_QUERY_IF_FOREGROUND;
	refs = IATRefCount(d);
	IATUnlock(mh, TRUE);
	UtilUpdateAdminFile();
    }
    if (refs > 1) {
	dword chars;

	memcpy(&chars, t.GT_chars, 4);
	MailboxAppMessage(MAM_DISPLAY_INBOX_PANEL, chars, t.GT_manufID, 0, 0);
    }
}

void InboxNotifyAppNotLoaded(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax; (void) bx; (void) cx; (void) dx;
}

void InboxNotifyNewForegroundApp(dword ax, dword bx, dword cx, dword dx)
{
    (void) ax;
    TokenFromWords(&inboxFocusApp, bx, cx, dx);
}

/* IATReleaseReference: a message of the application is gone; TRUE if the
 * application has no other message now (the list is built again) */
Boolean IATReleaseReference(word element)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    Boolean last;

    ElementArrayRemoveReference(arr, element, 0, NULL);
    last = IATRefCount(IATElement(arr, element)) == 1;
    IATUnlock(mh, TRUE);
    return last;
}

/* ---------------------------------------------------------------------
 * the list of the Inbox panel: the applications that have messages
 * ---------------------------------------------------------------------*/

typedef struct {
    GeodeToken	*out;
    word	max, count;
} AppsData;

static Boolean AppsCallback(void *element, void *data)
{
    AppsData *a = data;
    InboxAppData *d = element;

    /* (one reference is the entry's own: another one is a message) */
    if (d->IAD_meta.REH_refCount.WAAH_high != EA_FREE_ELEMENT &&
	IATRefCount(d) >= 2 && a->count < a->max)
	a->out[a->count++] = d->IAD_token;
    return FALSE;
}

/*
 * IATGetAppsWithMessages: the tokens of the applications that messages in
 * the Inbox are for, in the order of the array (at most `max').
 */
word IATGetAppsWithMessages(GeodeToken *tokens, word max)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    AppsData a;

    a.out = tokens;
    a.max = max;
    a.count = 0;
    ChunkArrayEnum(arr, &a, AppsCallback);
    IATUnlock(mh, FALSE);
    return a.count;
}

/* ---------------------------------------------------------------------
 * The trees of the application directories
 *
 * To see when a new application is installed: the IDs of every directory
 * under SP_APPLICATION and SP_SYS_APPLICATION (the asm kept a tree of
 * InboxDirNode in the token block, rebuilt every session; the file change
 * notification says the ID of the directory a file is created in, so the
 * IDs of all the directories are enough: a flat table here).  A new file in
 * one of them, or a new directory of one of the standard paths, gives the
 * applications that were not found another try (IAF_DONT_TRY_TO_LOCATE_
 * SERVER_AGAIN off).
 * ------------------------------------------------------------------- */
typedef struct {
    DiskHandle	DI_disk;
    FileID	DI_id;
} DirID;

static struct {
    DirID	*ids;
    word	count;
    word	max;
} dirTree[2];			/* SP_APPLICATION, SP_SYS_APPLICATION */

static void TreeAdd(word t, DiskHandle disk, FileID id)
{
    if (dirTree[t].count == dirTree[t].max) {
	word n = dirTree[t].max ? dirTree[t].max * 2 : 16;
	DirID *p = MBRealloc(dirTree[t].ids, n * sizeof(DirID));

	if (!p)
	    return;
	dirTree[t].ids = p;
	dirTree[t].max = n;
    }
    dirTree[t].ids[dirTree[t].count].DI_disk = disk;
    dirTree[t].ids[dirTree[t].count].DI_id = id;
    dirTree[t].count++;
}

/* IATScanDir: the IDs of the current directory and, below it, of every
 * subdirectory (the current directory is left as it was) */
static void IATScanDir(word t)
{
    MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch;
    FileEnumParams params;
    FileExtAttrDesc ret[2];
    MemHandle names;
    word notFit = 0, count, i;
    char *list;

    if (!blk)
	return;
    ch = FileGetCurrentPathIDs(blk);
    if (ch) {
	FilePathID *p;
	word n;

	MemLock(blk);
	p = LMemDerefHandles(blk, ch);
	n = LMemGetChunkSizeHandles(blk, ch) / sizeof(FilePathID);
	for (i = 0; i < n; i++)
	    TreeAdd(t, p[i].FPID_disk, p[i].FPID_id);
	MemUnlock(blk);
    }
    MemFree(blk);
    memset(&params, 0, sizeof(params));
    ret[0].FEAD_attr = FEA_NAME;
    ret[0].FEAD_value = (void *) 0;
    ret[0].FEAD_size = FILE_LONGNAME_BUFFER_SIZE;
    ret[1].FEAD_attr = FEA_END_OF_LIST;
    params.FEP_searchFlags = FESF_DIRS;
    params.FEP_returnAttrs = ret;
    params.FEP_returnSize = FILE_LONGNAME_BUFFER_SIZE;
    params.FEP_bufSize = FE_BUFSIZE_UNLIMITED;
    count = FileEnum(&params, &names, &notFit);
    if (!count)
	return;			/* (an error: as no subdirectory) */
    list = MemLock(names);
    for (i = 0; i < count; i++) {
	FilePushDir();
	if (FileSetCurrentPath(0, list + i * FILE_LONGNAME_BUFFER_SIZE))
	    IATScanDir(t);
	FilePopDir();
    }
    MemFree(names);
}

/* IATRebuildDirTree: the tree of SP_APPLICATION or SP_SYS_APPLICATION
 * made anew */
void IATRebuildDirTree(StandardPath sp)
{
    word t = (sp == SP_APPLICATION) ? 0 : 1;

    EC_ERROR_IF(sp != SP_APPLICATION && sp != SP_SYS_APPLICATION,
		MAILBOX_ERROR_BASE);
    MBFree(dirTree[t].ids);
    dirTree[t].ids = NULL;
    dirTree[t].count = dirTree[t].max = 0;
    FilePushDir();
    FileSetStandardPath(sp);
    IATScanDir(t);
    FilePopDir();
}

static Boolean TreeMatch(DiskHandle disk, FileID id)
{
    word t, i;

    for (t = 0; t < 2; t++)
	for (i = 0; i < dirTree[t].count; i++)
	    if (dirTree[t].ids[i].DI_disk == disk &&
		dirTree[t].ids[i].DI_id == id)
		return TRUE;
    return FALSE;
}

static Boolean MarkRescanCallback(void *element, void *data)
{
    InboxAppData *d = element;

    if (d->IAD_meta.REH_refCount.WAAH_high != EA_FREE_ELEMENT &&
	d->IAD_nameRef == IAD_UNKNOWN &&
	(d->IAD_flags & IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN)) {
	d->IAD_flags &= ~IAF_DONT_TRY_TO_LOCATE_SERVER_AGAIN;
	*(Boolean *) data = TRUE;
    }
    return FALSE;
}

/* IATMarkAllRescan: every token of an application that was not found gets
 * another try (IATMarkTokenRescan of the asm: the alias or not) */
void IATMarkAllRescan(void)
{
    MemHandle mh;
    optr arr = IATLock(&mh);
    Boolean changed = FALSE;

    ChunkArrayEnum(arr, &changed, MarkRescanCallback);
    IATUnlock(mh, changed);
}

/* IATStandardPathAdded: a directory is added to the standard path (disk):
 * if it is SP_APPLICATION or SP_SYS_APPLICATION or one of them is below
 * it, there may be more applications (FileStdPathCheckIfSubDir: 0 if the
 * second is below the first) */
static void IATStandardPathAdded(StandardPath sp)
{
    Boolean rebuilt = FALSE;

    if (sp == SP_APPLICATION || !FileStdPathCheckIfSubDir(sp, SP_APPLICATION)) {
	IATRebuildDirTree(SP_APPLICATION);
	rebuilt = TRUE;
    }
    if (sp == SP_SYS_APPLICATION ||
	!FileStdPathCheckIfSubDir(sp, SP_SYS_APPLICATION)) {
	IATRebuildDirTree(SP_SYS_APPLICATION);
	rebuilt = TRUE;
    }
    if (rebuilt)
	IATMarkAllRescan();
}

/*
 * InboxNotifyFileChange: a file or directory created in one of the
 * application directories (its directory's ID is the notification's), or a
 * directory added to a standard path
 */
void InboxNotifyFileChange(word changeType, DiskHandle disk, dword id)
{
    if (changeType == MB_FCNT_ADD_SP_DIRECTORY)
	IATStandardPathAdded((StandardPath) disk);
    else if (changeType == MB_FCNT_CREATE && TreeMatch(disk, id))
	IATMarkAllRescan();
}
