/*
 * adminInit.c -- after adminInit.asm: open or create the admin file
 * (in the mailbox directory), set it up, check its protocol, start the
 * session's transient structures.
 *
 * Differences to the asm: the driver maps are in memory, so they are made
 * anew in every session (the asm kept them in the file and called DMapInit
 * for an old file); the parts of the library that are not ported yet are
 * adminInterim.c's; the periodic update of the admin file (a timer of the
 * Inbox part) is the Main layer's.
 */
#include "mailboxInt.h"
#include <Ansi/string.h>
#include <initfile.h>

extern VMFileHandle adminFile, adminInitFile;
extern VMBlockHandle adminMap;
extern word adminAutoDeliveryTimeout;
extern ThreadHandle adminInitThread;
extern void AdminReady(void);

static const char adminMailboxCategory[] = "mailbox";
static const char adminAutoTimeoutKey[] = "autoDeliveryTimeout";

/*
 * AdminDeleteMessageFiles: every file in the mailbox directory goes (the
 * admin file is bad and with it the list of the message bodies).
 */
static void AdminDeleteMessageFiles(void)
{
    FileEnumParams params;
    FileExtAttrDesc ret[2];
    MemHandle names;
    word notFit = 0, count, i;
    char *list;

    memset(&params, 0, sizeof(params));
    ret[0].FEAD_attr = FEA_NAME;
    ret[0].FEAD_value = (void *) 0;
    ret[0].FEAD_size = FILE_LONGNAME_BUFFER_SIZE;
    ret[1].FEAD_attr = FEA_END_OF_LIST;
    params.FEP_searchFlags = FILE_ENUM_ALL_FILE_TYPES;
    params.FEP_returnAttrs = ret;
    params.FEP_returnSize = FILE_LONGNAME_BUFFER_SIZE;
    params.FEP_bufSize = FE_BUFSIZE_UNLIMITED;
    count = FileEnum(&params, &names, &notFit);
    if (!count)
	return;
    list = MemLock(names);
    for (i = 0; i < count; i++)
	FileDelete(list + i * FILE_LONGNAME_BUFFER_SIZE);
    MemFree(names);
}

/* AdminInitFile: a new admin file: its protocol, the map block, the parts */
static void AdminInitFile(VMFileHandle file)
{
    ProtocolNumber proto;
    VMBlockHandle map;
    MemHandle mh;
    AdminMapBlock *m;
    GeodeToken tok;
    word appTokens, outboxMedia, outboxReasons;

    proto.PN_major = ADMIN_PROTO_MAJOR;
    proto.PN_minor = ADMIN_PROTO_MINOR;
    EC_ERROR_IF(FileSetHandleExtAttributes(file, FEA_PROTOCOL, &proto,
					   sizeof(proto)),
		UNABLE_TO_SET_ADMIN_FILE_PROTOCOL);
    map = VMAlloc(file, sizeof(AdminMapBlock), MBVMID_MAP_BLOCK);
    VMSetMapBlock(file, map);
    m = VMLock(file, map, &mh);
    memset(m, 0, sizeof(*m));
    m->AMB_inbox = InboxCreate(&appTokens);
    m->AMB_appTokens = appTokens;
    m->AMB_outbox = OutboxCreate(&outboxMedia, &outboxReasons);
    m->AMB_outboxMedia = outboxMedia;
    m->AMB_outboxReasons = outboxReasons;
    m->AMB_nextTALID = 1;
    (void) tok;
    VMDirty(mh);
    VMUnlock(mh);
}

/*
 * AdminInitDriverMaps: the driver maps of this session (the data drivers
 * "MBDD", the transport drivers "MBTD", both of the Geoworks manufacturer),
 * their ids in the map block.
 */
static void AdminInitDriverMaps(AdminMapBlock *m)
{
    GeodeToken tok;

    memcpy(tok.GT_chars, "MBDD", 4);
    tok.GT_manufID = MANUFACTURER_ID_GEOWORKS;
    m->AMB_dataMap = DMapAlloc(&tok, MAILBOX_DATA_DRIVER_DIR, MBDD_PROTO_MAJOR,
			       MBDD_PROTO_MINOR, UtilNewDataDriver, 0);
    memcpy(tok.GT_chars, "MBTD", 4);
    m->AMB_transMap = DMapAlloc(&tok, MAILBOX_TRANS_DRIVER_DIR, MBTD_PROTO_MAJOR,
				MBTD_PROTO_MINOR, MediaNewTransport,
				DMAPF_AUTO_DETECT);
}

/* AdminInitVerifyProtocol: FALSE if the file is usable; it is closed if not */
static Boolean AdminInitVerifyProtocol(VMFileHandle file)
{
    ProtocolNumber proto;

    if (FileGetHandleExtAttributes(file, FEA_PROTOCOL, &proto, sizeof(proto))) {
	EC_WARNING(ADMIN_FILE_HAS_NO_PROTOCOL);
	VMClose(file, FALSE);
	return TRUE;
    }
    if (proto.PN_major > ADMIN_PROTO_MAJOR) {
	EC_WARNING(ADMIN_FILE_HAS_LATER_MAJOR_PROTOCOL);
	VMClose(file, FALSE);
	return TRUE;
    }
    if (proto.PN_major < ADMIN_PROTO_MAJOR) {
	/* an older major protocol: no upgrade, the file goes */
	VMClose(file, FALSE);
	return TRUE;
    }
    if (proto.PN_minor > ADMIN_PROTO_MINOR)
	EC_WARNING(ADMIN_FILE_HAS_LATER_MINOR_PROTOCOL);
    return FALSE;
}

static void AdminInitAutoDeliveryTimeout(void)
{
    word minutes = AUTO_DELIVERY_DEFAULT_TIMEOUT;
    dword ticks;

    InitFileReadInteger(adminMailboxCategory, adminAutoTimeoutKey, &minutes);
    ticks = (dword) minutes * 60;
    adminAutoDeliveryTimeout = ticks > 0xffff ? 0xffff : (word) ticks;
}

/*
 * AdminInit: open (create) the admin file; TRUE: it cannot be opened or
 * deleted.  A file that cannot be opened or has the wrong protocol is
 * deleted with all message files, and a new one made.
 */
Boolean AdminInit(void)
{
    VMFileHandle file;
    MemHandle mh;
    AdminMapBlock *m;
    Boolean created;
    char name[] = MAILBOX_ADMIN_FILE_NAME;

    AdminSemsInit();
    adminInitThread = ThreadGetInfo(0, TGIT_THREAD_HANDLE);
    MailboxPushToMailboxDir();
    for (;;) {
	file = VMOpen(name, VMAF_FORCE_READ_WRITE | VMAF_ALLOW_SHARED_MEMORY |
			    VMAF_USE_BLOCK_LEVEL_SYNCHRONIZATION |
			    VMAF_FORCE_DENY_WRITE, VMO_CREATE, 0);
	if (!file) {
	    EC_WARNING(MAILBOX_CANNOT_OPEN_ADMIN_FILE);
	    if (FileDelete(name)) {
		EC_WARNING(MAILBOX_CANNOT_OPEN_OR_DELETE_ADMIN_FILE);
		FilePopDir();
		return TRUE;
	    }
	    AdminDeleteMessageFiles();
	    continue;
	}
	created = ThreadGetError() == VM_CREATE_OK;
	adminInitFile = file;
	if (created || !VMGetMapBlock(file))
	    AdminInitFile(file);
	if (AdminInitVerifyProtocol(file)) {
	    adminInitFile = 0;
	    if (FileDelete(name)) {
		FilePopDir();
		return TRUE;
	    }
	    AdminDeleteMessageFiles();
	    continue;
	}
	break;
    }
    adminMap = VMGetMapBlock(file);
    m = VMLock(file, adminMap, &mh);
    m->AMB_media = MediaInit(&m->AMB_mediaTrans, m->AMB_media);
    m->AMB_vmStore = VMStoreInit(m->AMB_vmStore);
    AdminInitDriverMaps(m);
    InboxInit();
    OutboxInit();
    VMDirty(mh);
    VMUnlock(mh);
    AdminFixFile();
    VMUpdate(file);
    DMapInit(AdminGetDataDriverMap());
    DMapInit(AdminGetTransportDriverMap());
    UtilRegisterFileChangeCallback(DMapFileChange);
    adminFile = file;
    AdminReady();
    {
	word minutes;

	/* the timer that has the admin file brought up to date */
	if (InitFileReadInteger("mailbox", "adminFileUpdatePeriod", &minutes))
	    minutes = ADMIN_FILE_UPDATE_DEFAULT_PERIOD;
	if (minutes > 0xffff / 3600)
	    minutes = 0xffff / 3600;
	if (minutes < ADMIN_FILE_UPDATE_MIN_PERIOD)
	    minutes = ADMIN_FILE_UPDATE_MIN_PERIOD;
	MailboxAppMessage(MAM_START_ADMIN_FILE_UPDATE_TIMER,
			  (word) (minutes * 3600), 0, 0, 0);
    }
    AdminInitAutoDeliveryTimeout();
    FilePopDir();
    return FALSE;
}
