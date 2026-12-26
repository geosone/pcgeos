/*
 * mediaTransport.c -- after mediaTransport.asm: the map from the media to
 * the transports that use them.  A VM block of the admin file
 * (MBVMID_MEDIA_TRANSPORT) with two arrays: the media (a chunk array of
 * MediaTransportMediaElement: the medium, then for each transport that
 * works with it a MediaTransportMediaRef) and the transports (an element
 * array of transport, option and, for a picky transport, the formats it
 * takes).  When a medium or a transport is new, every transport driver
 * (every option) is asked whether it uses the medium
 * (DR_MBTD_CHECK_MEDIUM) and, if it does, for the verb, the abbreviation and
 * the number of bytes of an address that count (DR_MBTD_GET_MEDIUM_PARAMS).
 *
 * Port32: the moniker of the medium/transport pair is a text (the driver's
 * MBTDGMPA_moniker, or its verb), not a list of monikers; the verb, the
 * abbreviation and the moniker are C strings of the driver (copied into
 * chunks).  MediaGetTransportString gives the text; the UI makes its
 * monikers from it.
 * The notifications to the application (the lists have a new transport;
 * messages can be retrieved or poof messages be sent now) go through
 * MailboxAppMessage.  Port32/ABI.md 13gk.
 */
#include <string.h>
#include "mailboxInt.h"

typedef struct GEOS_PACKED {
    word	MTMR_transport;		/* element number in the transports */
    word	MTMR_verb;		/* chunk: the verb */
    word	MTMR_abbrev;		/* chunk: the abbreviation */
    word	MTMR_monikers;		/* chunk: the text of the moniker */
    word	MTMR_sigAddrBytes;
} MediaTransportMediaRef;

typedef struct GEOS_PACKED {
    MediumType			MTME_medium;
    MediaTransportMediaRef	MTME_transports[1];	/* any number */
} MediaTransportMediaElement;

#define MTME_BASE_SIZE	offsetof(MediaTransportMediaElement, MTME_transports)

static MediaTransportHeader *MTLock(MemHandle *mh)
{
    return VMLock(MailboxGetAdminFile(), AdminGetMediaTransportMap(), mh);
}

static optr MediaArr(MemHandle mh)
{
    return ConstructOptr(mh,
	((LMemBlockHeader *) MemDeref(mh))->LMBH_offset);
}

static optr TransArr(MemHandle mh)
{
    return ConstructOptr(mh,
	((LMemBlockHeader *) MemDeref(mh))->LMBH_offset + 2);
}

static MediaTransportHeader *Header(MemHandle mh)
{
    return MemDeref(mh);
}

/* the number of the medium's element, or -1 */
static int MTFindMedium(MemHandle mh, MediumType medium)
{
    optr arr = MediaArr(mh);
    word i, count = ChunkArrayGetCount(arr);

    for (i = 0; i < count; i++) {
	MediaTransportMediaElement *e = ChunkArrayElementToPtr(arr, i, NULL);

	if (e->MTME_medium.MET_id == medium.MET_id &&
	    e->MTME_medium.MET_manuf == medium.MET_manuf)
	    return i;
    }
    return -1;
}

/*
 * MTFindTransport: the element number of the transport (and the option,
 * unless it is MAILBOX_ANY_TRANSPORT_OPTION), or -1
 */
static int MTFindTransport(MemHandle mh, MailboxTransport transport,
			   word option)
{
    optr arr = TransArr(mh);
    word i, count = ChunkArrayGetCount(arr);

    for (i = 0; i < count; i++) {
	MediaTransportElement *e = ChunkArrayElementToPtr(arr, i, NULL);

	if (e->MTE_meta.REH_refCount.WAAH_high == EA_FREE_ELEMENT)
	    continue;
	if (e->MTE_transportId == transport.MT_id &&
	    e->MTE_transportManuf == transport.MT_manuf &&
	    (option == (word) MAILBOX_ANY_TRANSPORT_OPTION ||
	     e->MTE_transOption == option))
	    return i;
    }
    return -1;
}

/* the reference of the medium's element to the transport, or NULL */
static MediaTransportMediaRef *MTFindTransportInMediumEntry(MemHandle mh,
							     word mediumNum,
							     word transNum)
{
    word size;
    MediaTransportMediaElement *e =
	ChunkArrayElementToPtr(MediaArr(mh), mediumNum, &size);
    word i, n = (size - MTME_BASE_SIZE) / sizeof(MediaTransportMediaRef);

    for (i = 0; i < n; i++)
	if (e->MTME_transports[i].MTMR_transport == transNum)
	    return &e->MTME_transports[i];
    return NULL;
}

static ChunkHandle MTStoreText(MemHandle mh, const char *text)
{
    ChunkHandle ch;
    word len;

    if (!text)
	return 0;
    len = (word) strlen(text) + 1;
    ch = LMemAlloc(mh, len);
    memcpy(LMemDerefHandles(mh, ch), text, len);
    return ch;
}

/* the update is told to the lists that show the transports (once for all
 * that was added) */
static void MTMaybeSendUpdate(MemHandle mh)
{
    if (!Header(mh)->MTH_sendUpdate)
	return;
    Header(mh)->MTH_sendUpdate = FALSE;
    MailboxAppMessage(MAM_NEW_TRANSPORT, 0, 0, 0, MAPP_FORCE_QUEUE);
}

/*
 * MTGetFormatsIfNecessary: a picky transport takes only some body formats:
 * the chunk of them (in the element), if the driver tells
 */
static void MTGetFormatsIfNecessary(MemHandle mh, word transNum,
				    MailboxTransport transport, word caps)
{
    GeodeLoadError err;
    GeodeHandle gh;
    MBTDInfoC *info;
    DriverRegs regs;
    word n;
    ChunkHandle ch;
    MediaTransportElement *e;

    if (!(caps & MBTC_PICKY))
	return;
    gh = MailboxLoadTransportDriver(transport, &err);
    if (!gh) {
	EC_WARNING(FAILED_TO_GET_FORMATS_FROM_PICKY_DRIVER);
	return;
    }
    info = (MBTDInfoC *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = NULL;
    regs.DR_ax = 0;
    if (DriverCall(&info->MBTDI_common, DR_MBTD_ESC_GET_FORMATS, &regs)) {
	MailboxFreeDriver(gh);
	EC_WARNING(FAILED_TO_GET_FORMATS_FROM_PICKY_DRIVER);
	return;
    }
    n = (word) regs.DR_ax;
    ch = LMemAlloc(mh, n * sizeof(MailboxDataFormat));
    memset(LMemDerefHandles(mh, ch), 0, n * sizeof(MailboxDataFormat));
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = LMemDerefHandles(mh, ch);
    regs.DR_ax = n;
    DriverCall(&info->MBTDI_common, DR_MBTD_ESC_GET_FORMATS, &regs);
    MailboxFreeDriver(gh);
    e = ChunkArrayElementToPtr(TransArr(mh), transNum, NULL);
    e->MTE_formats = ch;
}

typedef struct {
    MailboxTransport	transport;
    word		option;
} TransCompare;

static Boolean TransCompareCallback(void *toAdd, void *fromArray, dword data)
{
    const MediaTransportElement *a = toAdd, *b = fromArray;

    (void) data;
    return a->MTE_transportId == b->MTE_transportId &&
	   a->MTE_transportManuf == b->MTE_transportManuf &&
	   a->MTE_transOption == b->MTE_transOption;
}

/*
 * MTAddTransport: the transport and option in the array of transports
 * (a reference more if it is there); the element number.  A new one
 * changes what the system can do: messages retrieved, poof messages sent.
 */
static word MTAddTransport(MemHandle mh, MailboxTransport transport,
			   word option)
{
    MediaTransportElement e;
    word token;
    int known = MTFindTransport(mh, transport, option);
    word attrs = 0, oldCaps, changed;
    dword drvToken = MailboxMakeToken(transport.MT_id, transport.MT_manuf);

    memset(&e, 0, sizeof(e));
    e.MTE_transportId = transport.MT_id;
    e.MTE_transportManuf = transport.MT_manuf;
    e.MTE_transOption = option;
    token = ElementArrayAddElement(TransArr(mh), &e, 0, TransCompareCallback);
    if (known >= 0)
	return token;
    {
	Boolean bad = DMapGetAttributes(AdminGetTransportDriverMap(), drvToken,
					&attrs);

	EC_ERROR_IF(bad, HOW_CAN_TRANSPORT_DRIVER_BE_INVALID);
	if (bad)
	    attrs = 0;
    }
    MTGetFormatsIfNecessary(mh, token, transport, attrs);
    oldCaps = Header(mh)->MTH_allCaps;
    Header(mh)->MTH_allCaps = oldCaps | attrs;
    changed = oldCaps ^ Header(mh)->MTH_allCaps;
    if (changed & MBTC_MESSAGE_RETRIEVE)
	MailboxAppMessage(MAM_MESSAGE_RETRIEVAL_POSSIBLE, 0, 0, 0,
			  MAPP_FORCE_QUEUE);
    if (changed & (MBTC_CAN_SEND_QUICK_MESSAGE | MBTC_CAN_SEND_FILE |
		   MBTC_CAN_SEND_CLIPBOARD))
	MailboxAppMessage(MAM_NEW_POOF_MESSAGE_POSSIBLE, 0, 0, 0,
			  MAPP_FORCE_QUEUE);
    return token;
}

/*
 * MTGetMediumParams: the driver says how a message goes to the medium
 * through this option of the transport: the pair is entered in the map
 */
static void MTGetMediumParams(MemHandle mh, GeodeHandle driver,
			      MailboxTransport transport, word option,
			      MediumType medium, word mediumNum)
{
    MBTDInfoC *info = (MBTDInfoC *) GeodeInfoDriver(driver);
    MBTDGetMediumParamsArgs args;
    DriverRegs regs;
    MediaTransportMediaRef ref;
    word size;
    MediaTransportMediaElement *e;

    memset(&args, 0, sizeof(args));
    args.MBTDGMPA_medium = medium;
    args.MBTDGMPA_significantAddrBytes = MBTD_ALL_BYTES_SIGNIFICANT;
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &args;
    regs.DR_ax = option;
    if (DriverCall(&info->MBTDI_common, DR_MBTD_GET_MEDIUM_PARAMS, &regs))
	return;
    memset(&ref, 0, sizeof(ref));
    ref.MTMR_verb = MTStoreText(mh, args.MBTDGMPA_verb);
    ref.MTMR_abbrev = MTStoreText(mh, args.MBTDGMPA_abbrev);
    ref.MTMR_monikers = MTStoreText(mh, args.MBTDGMPA_moniker ?
				    args.MBTDGMPA_moniker : args.MBTDGMPA_verb);
    ref.MTMR_sigAddrBytes = args.MBTDGMPA_significantAddrBytes;
    ref.MTMR_transport = MTAddTransport(mh, transport, option);
    ChunkArrayElementToPtr(MediaArr(mh), mediumNum, &size);
    ChunkArrayElementResize(MediaArr(mh), mediumNum,
			    size + sizeof(MediaTransportMediaRef));
    e = ChunkArrayElementToPtr(MediaArr(mh), mediumNum, NULL);
    memcpy((byte *) e + size, &ref, sizeof(ref));
    Header(mh)->MTH_sendUpdate = TRUE;
    VMDirty(mh);
}

/*
 * MTCheckMediumCommon: the transport (every option of it that is not known
 * for the medium yet) is asked whether it uses the medium
 */
static void MTCheckMediumCommon(MemHandle mh, MailboxTransport transport,
				MediumType medium, word mediumNum)
{
    GeodeLoadError err;
    GeodeHandle gh = MailboxLoadTransportDriver(transport, &err);
    MBTDInfoC *info;
    DriverRegs regs;
    word count, option;

    EC_WARNING_IF(!gh, UNABLE_TO_LOAD_TRANSPORT_DRIVER_WHEN_ADDING_MEDIUM);
    if (!gh)
	return;
    info = (MBTDInfoC *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    DriverCall(&info->MBTDI_common, DR_MBTD_GET_TRANSPORT_OPTIONS_INFO, &regs);
    count = (word) regs.DR_cx;
    for (option = count; option-- > 0; ) {
	int known = MTFindTransport(mh, transport, option);

	if (known >= 0 &&
	    MTFindTransportInMediumEntry(mh, mediumNum, known))
	    continue;
	memset(&regs, 0, sizeof(regs));
	regs.DR_cx = medium.MET_manuf;
	regs.DR_dx = medium.MET_id;
	regs.DR_ax = option;
	/* the carry set: the option does use the medium */
	if (DriverCall(&info->MBTDI_common, DR_MBTD_CHECK_MEDIUM, &regs))
	    MTGetMediumParams(mh, gh, transport, option, medium, mediumNum);
    }
    MailboxFreeDriver(gh);
}

static MailboxTransport TokenTransport(dword token)
{
    MailboxTransport t;

    memset(&t, 0, sizeof(t));
    t.MT_id = (word) token;
    t.MT_manuf = (word) (token >> 16);
    return t;
}

/* a new medium: every transport driver is asked about it; its element
 * number */
static word MTAddMedium(MemHandle mh, MediumType medium)
{
    optr arr = MediaArr(mh);
    word num, i, count;
    MediaTransportMediaElement *e;
    ChunkHandle tokens;
    dword *t;

    ChunkArrayAppend(arr, MTME_BASE_SIZE);
    num = ChunkArrayGetCount(arr) - 1;
    e = ChunkArrayElementToPtr(arr, num, NULL);
    e->MTME_medium = medium;
    EC_ERROR_IF(Header(mh)->MTH_sendUpdate, MEDIA_TRANSPORT_MAP_INVALID);
    Header(mh)->MTH_sendUpdate = FALSE;
    tokens = DMapGetAllTokens(mh, AdminGetTransportDriverMap());
    count = ChunkArrayGetCount(ConstructOptr(mh, tokens));
    for (i = 0; i < count; i++) {
	t = ChunkArrayElementToPtr(ConstructOptr(mh, tokens), i, NULL);
	MTCheckMediumCommon(mh, TokenTransport(*t), medium, num);
    }
    LMemFree(ConstructOptr(mh, tokens));
    MTMaybeSendUpdate(mh);
    return num;
}

/*
 * MediaTransportNewMedium: a medium is there (the status layer): the map
 * has it if it had not
 */
void MediaTransportNewMedium(MediumType medium)
{
    MemHandle mh;

    MTLock(&mh);
    if (MTFindMedium(mh, medium) < 0)
	MTAddMedium(mh, medium);
    VMDirty(mh);
    VMUnlock(mh);
}

/*
 * MediaEnsureTransportInfo: the medium and the transport with its option are
 * in the map (the transport is asked if not)
 */
void MediaEnsureTransportInfo(MailboxTransport transport, word transOption,
			      MediumType medium)
{
    MemHandle mh;
    int num, known;

    MTLock(&mh);
    num = MTFindMedium(mh, medium);
    if (num < 0)
	num = MTAddMedium(mh, medium);
    known = MTFindTransport(mh, transport, transOption);
    if (known < 0 || !MTFindTransportInMediumEntry(mh, num, known)) {
	EC_ERROR_IF(Header(mh)->MTH_sendUpdate, MEDIA_TRANSPORT_MAP_INVALID);
	Header(mh)->MTH_sendUpdate = FALSE;
	MTCheckMediumCommon(mh, transport, medium, num);
	MTMaybeSendUpdate(mh);
    }
    VMDirty(mh);
    VMUnlock(mh);
}

/* the reference of the medium to the transport (and option); the map is
 * locked by the caller */
static MediaTransportMediaRef *MTGetRef(MemHandle mh, MediumType medium,
					MailboxTransport transport, word option)
{
    int num = MTFindMedium(mh, medium), known;

    if (num < 0)
	return NULL;
    known = MTFindTransport(mh, transport, option);
    if (known < 0)
	return NULL;
    return MTFindTransportInMediumEntry(mh, num, known);
}

/* the number of bytes of an address of this medium and transport that
 * count (0xffff: all) */
word MediaGetTransportSigAddrBytes(MediumType medium, MailboxTransport transport,
				   word transOption)
{
    MemHandle mh;
    MediaTransportMediaRef *r;
    word bytes = MBTD_ALL_BYTES_SIGNIFICANT;

    MTLock(&mh);
    r = MTGetRef(mh, medium, transport, transOption);
    if (r)
	bytes = r->MTMR_sigAddrBytes;
    VMUnlock(mh);
    return bytes;
}

/* the verb of the pair (MBAlloc'ed text; MBFree it); NULL if there is
 * none */
char *MediaGetTransportVerb(MediumType medium, MailboxTransport transport,
			    word transOption)
{
    MemHandle mh;
    MediaTransportMediaRef *r;
    char *text = NULL;

    MTLock(&mh);
    r = MTGetRef(mh, medium, transport, transOption);
    if (r && r->MTMR_verb) {
	const char *v = LMemDerefHandles(mh, r->MTMR_verb);

	text = MBAlloc((word) strlen(v) + 1);
	if (text)
	    strcpy(text, v);
    }
    VMUnlock(mh);
    return text;
}

/* the text of the moniker of the pair (MBAlloc'ed; MBFree it); NULL if the
 * pair is not known */
char *MediaGetTransportString(MediumType medium, MailboxTransport transport,
			     word transOption)
{
    MemHandle mh;
    MediaTransportMediaRef *r;
    char *text = NULL;

    MTLock(&mh);
    r = MTGetRef(mh, medium, transport, transOption);
    if (r && r->MTMR_monikers) {
	const char *v = LMemDerefHandles(mh, r->MTMR_monikers);

	text = MBAlloc((word) strlen(v) + 1);
	if (text)
	    strcpy(text, v);
    }
    VMUnlock(mh);
    return text;
}

/* the abbreviation of the transport for the medium (MBAlloc'ed text) */
char *MediaGetTransportAbbrev(MediumType medium, MailboxTransport transport,
			      word transOption)
{
    MemHandle mh;
    MediaTransportMediaRef *r;
    char *text = NULL;

    MTLock(&mh);
    r = MTGetRef(mh, medium, transport, transOption);
    if (r && r->MTMR_abbrev) {
	const char *v = LMemDerefHandles(mh, r->MTMR_abbrev);

	text = MBAlloc((word) strlen(v) + 1);
	if (text)
	    strcpy(text, v);
    }
    VMUnlock(mh);
    return text;
}

/*
 * MediaGetTransports: the transports (and options) that work with the
 * medium; at most `max' are given; the number there are
 */
word MediaGetTransports(MediumType medium, MailboxTransport *list,
			word *options, word max)
{
    MemHandle mh;
    int num;
    word n = 0, size, i, count;
    MediaTransportMediaElement *e;

    MTLock(&mh);
    num = MTFindMedium(mh, medium);
    if (num >= 0) {
	e = ChunkArrayElementToPtr(MediaArr(mh), num, &size);
	count = (size - MTME_BASE_SIZE) / sizeof(MediaTransportMediaRef);
	for (i = 0; i < count; i++) {
	    word t;
	    MediaTransportElement *te;

	    e = ChunkArrayElementToPtr(MediaArr(mh), num, NULL);
	    t = e->MTME_transports[i].MTMR_transport;
	    te = ChunkArrayElementToPtr(TransArr(mh), t, NULL);
	    if (n < max) {
		memset(&list[n], 0, sizeof(list[n]));
		list[n].MT_id = te->MTE_transportId;
		list[n].MT_manuf = te->MTE_transportManuf;
		options[n] = te->MTE_transOption;
	    }
	    n++;
	}
    }
    VMUnlock(mh);
    return n;
}

/*
 * MediaGetAllTransports: every pair of medium, transport and option the map
 * has; at most `max' are given, the number there are
 */
word MediaGetAllTransports(MediaTransportPair *list, word max)
{
    MemHandle mh;
    word n = 0, m, mcount;

    MTLock(&mh);
    mcount = ChunkArrayGetCount(MediaArr(mh));
    for (m = 0; m < mcount; m++) {
	word size, i, count;
	MediaTransportMediaElement *e =
	    ChunkArrayElementToPtr(MediaArr(mh), m, &size);

	count = (size - MTME_BASE_SIZE) / sizeof(MediaTransportMediaRef);
	for (i = 0; i < count; i++) {
	    MediaTransportElement *te;

	    e = ChunkArrayElementToPtr(MediaArr(mh), m, NULL);
	    te = ChunkArrayElementToPtr(TransArr(mh),
					e->MTME_transports[i].MTMR_transport,
					NULL);
	    if (n < max) {
		memset(&list[n], 0, sizeof(list[n]));
		list[n].MTP_medium = e->MTME_medium;
		list[n].MTP_transport.MT_id = te->MTE_transportId;
		list[n].MTP_transport.MT_manuf = te->MTE_transportManuf;
		list[n].MTP_transOption = te->MTE_transOption;
	    }
	    n++;
	}
    }
    VMUnlock(mh);
    return n;
}

/* what all the transports that have a usable medium can do together */
word MediaGetAllTransportCapabilities(void)
{
    MemHandle mh;
    word caps;

    MTLock(&mh);
    caps = Header(mh)->MTH_allCaps;
    VMUnlock(mh);
    return caps;
}

/*
 * MediaCheckSupportedFormat: the transport takes one of the body formats
 * (a list ended by a format of id and manufacturer 0)?  A transport that
 * is not picky takes any; an unknown one none.
 */
Boolean MediaCheckSupportedFormat(MailboxTransport transport, word option,
				  const MailboxDataFormat *possible)
{
    MemHandle mh;
    int num;
    Boolean ok = FALSE;

    MTLock(&mh);
    num = MTFindTransport(mh, transport, option);
    EC_WARNING_IF(num < 0, ASKED_FOR_FORMATS_OF_UNKNOWN_TRANSPORT);
    if (num >= 0) {
	MediaTransportElement *e = ChunkArrayElementToPtr(TransArr(mh), num,
							  NULL);

	if (!e->MTE_formats) {
	    ok = TRUE;
	} else {
	    word cnt = LMemGetChunkSizeHandles(mh, e->MTE_formats) /
		       sizeof(MailboxDataFormat), i;

	    for (; (possible->MDF_id || possible->MDF_manuf) && !ok;
		 possible++) {
		const MailboxDataFormat *f = LMemDerefHandles(mh, e->MTE_formats);

		for (i = 0; i < cnt; i++)
		    if (f[i].MDF_id == possible->MDF_id &&
			f[i].MDF_manuf == possible->MDF_manuf) {
			ok = TRUE;
			break;
		    }
	    }
	}
    }
    VMUnlock(mh);
    return ok;
}

/* ---------------------------------------------------------------------
 * a transport driver that is new: the map (every medium) learns it
 * ------------------------------------------------------------------- */

/* the driver is told once, when it is loaded first, that it is new */
static Boolean MTNotifyFirstLoad(word cx, word dx, GeodeHandle driver)
{
    DriverRegs regs;
    MBTDInfoC *info = (MBTDInfoC *) GeodeInfoDriver(driver);

    (void) cx; (void) dx;
    memset(&regs, 0, sizeof(regs));
    DriverCall(&info->MBTDI_common, DR_MBTD_ESC_FIRST_TIME_LOADED, &regs);
    return FALSE;
}

/*
 * MediaNewTransport: the init routine of the transport driver map (the
 * driver was found): the process thread has the map ask the driver about
 * all media, and the driver learns that it is new when it is first loaded
 */
void MediaNewTransport(const char *name, dword token, DMapHandle map)
{
    (void) name;
    MediaQueueNewTransport(token);
    DMapRegisterLoadCallback(map, token, MTNotifyFirstLoad, 0, 0);
}

/* MSG_MP_NEW_TRANSPORT: the transport asks about each medium */
void MediaTransportNewTransport(dword token)
{
    MemHandle mh;
    word i, count;
    optr arr;
    MailboxTransport transport = TokenTransport(token);

    MTLock(&mh);
    arr = MediaArr(mh);
    EC_ERROR_IF(Header(mh)->MTH_sendUpdate, MEDIA_TRANSPORT_MAP_INVALID);
    Header(mh)->MTH_sendUpdate = FALSE;
    count = ChunkArrayGetCount(arr);
    for (i = 0; i < count; i++) {
	MediaTransportMediaElement *e = ChunkArrayElementToPtr(arr, i, NULL);
	MediumType medium = e->MTME_medium;

	MTCheckMediumCommon(mh, transport, medium, i);
    }
    MTMaybeSendUpdate(mh);
    VMDirty(mh);
    VMUnlock(mh);
}

/* where there is no process (a test) a new transport is not queued */
__attribute__((weak)) void MediaQueueNewTransport(dword token)
{
    (void) token;
}
