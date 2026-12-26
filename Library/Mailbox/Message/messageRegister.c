/*
 * messageRegister.c -- after messageRegister.asm: registering a message
 * (MailboxRegisterMessage: a descriptor item in the inbox or the outbox
 * queue, the body stored by its data driver, subject and addresses in
 * chunks of its block), changing the body format, deleting, replying.
 *
 * A message has two references when it is registered: its own (the
 * allocation) and the queue's (DBQAdd); MailboxDeleteMessage takes both.
 */
#include "mailboxInt.h"
#include <string.h>
#include <timedate.h>
#include <geosdriver.h>

static MailboxError MessageSubject(optr ref, const char *summary);

/* the message is in the queue it says (the local transport is the inbox) */
static Boolean IsLocalTransport(const MailboxTransport *t)
{
    return t->MT_manuf == 0 && t->MT_id == GMTID_LOCAL;
}

/*
 * MessageLoadDataDriver: the storage's driver and the sizes of its
 * references.
 */
MailboxError MessageLoadDataDriver(MailboxStorage storage, GeodeHandle *driver,
				   word *mboxRefSize, word *appRefSize)
{
    GeodeLoadError err;
    GeodeHandle gh;
    MBDDInfo *info;

    if (MailboxLoadDataDriverByToken(MailboxMakeToken(storage.MS_id,
						      storage.MS_manuf),
				     &err, &gh)) {
	EC_WARNING(UNABLE_TO_LOAD_DATA_DRIVER);
	return ME_CANNOT_LOAD_DATA_DRIVER;
    }
    info = (MBDDInfo *) GeodeInfoDriver(gh);
    *driver = gh;
    *mboxRefSize = info->MBDDI_mboxRefSize;
    *appRefSize = info->MBDDI_appRefSize;
    return ME_SUCCESS;
}

#if ERROR_CHECK
static Boolean ValidDate(FileDateAndTime fdt)
{
    word date = (word) fdt, time = (word) (fdt >> 16);
    word month, day;

    if (date == time)
	return date == 0 || date == 0xffff;	/* NOW, ETERNITY */
    month = (date & FD_MONTH) >> FD_MONTH_OFFSET;
    day = date & FD_DAY;
    return month >= 1 && month <= 12 && day >= 1 && day <= 31 &&
	   ((time & FT_HOUR) >> FT_HOUR_OFFSET) <= 23 &&
	   ((time & FT_MINUTE) >> FT_MINUTE_OFFSET) <= 59 &&
	   (time & FT_2SECOND) <= 29;
}
#endif

static void StoreFixedData(optr ref, const MailboxRegisterMessageArgs *a)
{
    MailboxMessageDesc *d = MessageDesc(ref);

    d->MMD_subject = 0;
    d->MMD_bodyRef = 0;
    d->MMD_transAddrs = 0;
    d->MMD_bodyStorageId = a->MRA_bodyStorage.MS_id;
    d->MMD_bodyStorageManuf = a->MRA_bodyStorage.MS_manuf;
    d->MMD_bodyFormatId = a->MRA_bodyFormat.MDF_id;
    d->MMD_bodyFormatManuf = a->MRA_bodyFormat.MDF_manuf;
    d->MMD_transportId = (word) a->MRA_transport.MT_id;
    d->MMD_transportManuf = a->MRA_transport.MT_manuf;
    d->MMD_transOption = (word) a->MRA_transOption;
    memcpy(d->MMD_destAppChars, a->MRA_destApp.GT_chars, 4);
    d->MMD_destAppManuf = a->MRA_destApp.GT_manufID;
    EC_ERROR_IF(!ValidDate(a->MRA_startBound), INVALID_START_TIME);
    EC_ERROR_IF(!ValidDate(a->MRA_endBound), INVALID_END_TIME);
    d->MMD_transWinOpen = a->MRA_startBound;
    d->MMD_transWinClose = a->MRA_endBound;
    d->MMD_transData = a->MRA_transData;
    EC_ERROR_IF(a->MRA_flags & ~0x00ff, INVALID_MESSAGE_FLAGS);
    EC_ERROR_IF(((a->MRA_flags & MMF_PRIORITY) >> MMF_PRIORITY_OFFSET) >
		MMP_THIRD_CLASS, INVALID_MESSAGE_PRIORITY);
    EC_ERROR_IF(((a->MRA_flags & MMF_VERB) >> MMF_VERB_OFFSET) > MDV_FILE,
		INVALID_DELIVERY_VERB);
    d->MMD_flags = a->MRA_flags;
    {
	TimerFileDateTime t = TimerGetFileDateTime();

	d->MMD_registered = ((dword) t.TFDT_fileTime << 16) | t.TFDT_fileDate;
    }
}

/* MRCheckBodyFormat: a transport that is not local may refuse the format */
static MailboxError CheckBodyFormat(optr ref)
{
    MailboxMessageDesc *d = MessageDesc(ref);
    MailboxDataFormat format;
    GeodeHandle gh;
    GeodeLoadError err;
    DriverRegs regs;
    DMapDriverInfo *info;
    dword token;
    Boolean failed;

    if (d->MMD_transportManuf == 0 && d->MMD_transportId == GMTID_LOCAL)
	return ME_SUCCESS;
    format.MDF_id = d->MMD_bodyFormatId;
    format.MDF_manuf = d->MMD_bodyFormatManuf;
    token = MailboxMakeToken(d->MMD_transportId, d->MMD_transportManuf);
    failed = DMapLoad(AdminGetTransportDriverMap(), token, &err, &gh);
    if (failed)
	return ME_SUCCESS;		/* cannot ask: let it through */
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &format;
    regs.DR_bx = 1;
    DriverCall(&info->DMDI_common, DR_MBTD_CHOOSE_FORMAT, &regs);
    DMapUnload(AdminGetTransportDriverMap(), token);
    return (word) regs.DR_ax == 0 ? ME_SUCCESS : ME_UNSUPPORTED_BODY_FORMAT;
}

/*
 * StoreBody: the data driver stores the body; the reference is made in a
 * new chunk of the message's block.
 */
static MailboxError StoreBody(optr ref, const MailboxRegisterMessageArgs *a)
{
    GeodeHandle gh;
    word mboxSize, appSize;
    MailboxError e = CheckBodyFormat(ref);
    ChunkHandle ch;
    MBDDBodyRefs refs;
    DriverRegs regs;
    DMapDriverInfo *info;
    Boolean failed;

    if (e)
	return e;
    e = MessageLoadDataDriver(a->MRA_bodyStorage, &gh, &mboxSize, &appSize);
    if (e)
	return e;
    ch = LMemAlloc(OptrToHandle(ref), mboxSize);
    if (!ch) {
	MailboxFreeDriver(gh);
	return ME_NOT_ENOUGH_MEMORY;
    }
    MessageDesc(ref)->MMD_bodyRef = ch;
    EC_ERROR_IF(!a->MRA_bodyRef, MAILBOX_NULL_BODY_REF);
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = (void *) a->MRA_bodyRef;
    refs.MBDDBR_appRefLen = a->MRA_bodyRefLen;
    refs.MBDDBR_mboxRef = ConstructOptr(OptrToHandle(ref), ch);
    refs.MBDDBR_mboxRefLen = mboxSize;
    refs.MBDDBR_flags = a->MRA_flags;
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = &refs;
    failed = DriverCall(&info->DMDI_common, DR_MBDD_STORE_BODY, &regs);
    MailboxFreeDriver(gh);
    if (failed) {
	word body = MessageDesc(ref)->MMD_bodyRef;

	MessageDesc(ref)->MMD_bodyRef = 0;
	if (body)
	    LMemFree(ConstructOptr(OptrToHandle(ref), body));
	return (MailboxError) regs.DR_ax;
    }
    return ME_SUCCESS;
}

static MailboxError MessageSubject(optr ref, const char *summary)
{
    word size = (word) (strlen(summary) + 1);
    ChunkHandle ch;

    EC_ERROR_IF(size > MAILBOX_MAX_SUBJECT, MESSAGE_SUBJECT_TOO_LONG);
    ch = LMemAlloc(OptrToHandle(ref), size);
    if (!ch)
	return ME_NOT_ENOUGH_MEMORY;
    MessageDesc(ref)->MMD_subject = ch;
    memcpy(LMemDerefHandles(OptrToHandle(ref), ch), summary, size);
    return ME_SUCCESS;
}

static MailboxError StoreAddresses(optr ref,
				   const MailboxRegisterMessageArgs *a)
{
    ChunkHandle ch;

    if (!a->MRA_numTransAddrs)
	return IsLocalTransport(&a->MRA_transport) ? ME_SUCCESS
						   : ME_ADDRESS_INVALID;
    ch = ChunkArrayCreate(OptrToHandle(ref), 0, 0, 0);
    if (!ch)
	return ME_NOT_ENOUGH_MEMORY;
    MessageDesc(ref)->MMD_transAddrs = ch;
    if (IsLocalTransport(&a->MRA_transport))
	return InboxStoreAddresses(ref, a->MRA_transAddrs, a->MRA_numTransAddrs,
				   (word) a->MRA_transOption);
    return OutboxStoreAddresses(ref, a->MRA_transAddrs, a->MRA_numTransAddrs,
				(word) a->MRA_transOption);
}

/*
 * MessageStoreAddress: one MailboxTransAddr appended to the message's
 * address array (the opaque address, then the null-terminated text); the
 * medium is the index to store.  TRUE on error.
 */
Boolean MessageStoreAddress(optr msg, const MailboxTransAddr *addr, word medium)
{
    optr arr = ConstructOptr(OptrToHandle(msg),
			     MessageDesc(msg)->MMD_transAddrs);
    word userSize = addr->MTA_userTransAddr
		    ? (word) (strlen(addr->MTA_userTransAddr) + 1) : 1;
    word size = (word) (sizeof(MailboxInternalTransAddr) +
			addr->MTA_transAddrLen + userSize);
    MailboxInternalTransAddr *e = ChunkArrayAppend(arr, size);
    byte *p;

    if (!e)
	return TRUE;
    memset(e, 0, sizeof(*e));
    e->MITA_medium = medium;
    e->MITA_flags = MAS_EXISTS << MTF_STATE_SHIFT;
    e->MITA_next = MITA_NIL;
    e->MITA_reason = 0xffff;
    e->MITA_opaqueLen = (word) addr->MTA_transAddrLen;
    p = MITA_OPAQUE(e);
    memcpy(p, addr->MTA_transAddr, addr->MTA_transAddrLen);
    p += addr->MTA_transAddrLen;
    if (addr->MTA_userTransAddr)
	memcpy(p, addr->MTA_userTransAddr, userSize);
    else
	*p = '\0';
    return FALSE;
}

/* a registration that failed: the item goes, the body as asked */
static void FreeFailed(VMBlockHandle queue, MailboxMessage msg, Boolean inQueue)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    (void) queue;
    (void) inQueue;
    if (d && !(d->MMD_flags & (MMF_BODY_DATA_VOLATILE |
			       MMF_DELETE_BODY_AFTER_TRANSMISSION))) {
	word body = d->MMD_bodyRef;

	d->MMD_bodyRef = 0;
	if (body) {
	    LMemFree(ConstructOptr(OptrToHandle(ref), body));
	    MessageDirty(ref);
	}
    }
    if (d)
	MessageUnlock(ref);
    DBQFree(MailboxGetAdminFile(), msg);
    UtilUpdateAdminFile();
}

MailboxError MailboxRegisterMessage(MailboxRegisterMessageArgs *a,
				    MailboxMessage *msg)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle queue = IsLocalTransport(&a->MRA_transport)
			  ? AdminGetInbox() : AdminGetOutbox();
    MailboxMessage m = DBQAlloc(file, queue);
    optr ref;
    MailboxError e;
    word r;

    if (!m)
	return ME_NOT_ENOUGH_MEMORY;
    MessageLock(m, &ref);
    StoreFixedData(ref, a);
    e = StoreBody(ref, a);
    if (!e)
	e = MessageSubject(ref, a->MRA_summary);
    if (!e)
	e = StoreAddresses(ref, a);
    MessageDirty(ref);
    MessageUnlock(ref);
    if (e) {
	FreeFailed(queue, m, FALSE);
	return e;
    }
    DBQAdd(file, queue, m);
    r = VMUpdate(file);
    if (r == VM_UPDATE_BLOCK_WAS_LOCKED)
	UtilUpdateAdminFile();
    else if (r) {
	MailboxError disk = r == VM_UPDATE_INSUFFICIENT_DISK_SPACE
			    ? ME_INSUFFICIENT_DISK_SPACE : ME_UNKNOWN_DISK_ERROR;

	DBQRemove(file, queue, m);
	FreeFailed(queue, m, TRUE);
	return disk;
    }
    *msg = m;
    return ME_SUCCESS;
}

/* the body of the message, new: the old one is deleted if asked */
static MailboxError ChangeBody(MailboxMessage msg,
			       const MailboxRegisterMessageArgs *a,
			       word newFlags)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    MailboxError e;
    word body;

    if (!d)
	return ME_INVALID_MESSAGE;
    MUCleanupDeleteBody(ref);
    d = MessageDesc(ref);
    d->MMD_flags &= ~(MMF_BODY_DATA_VOLATILE |
		      MMF_DELETE_BODY_AFTER_TRANSMISSION | MIMF_BODY_STOLEN);
    d->MMD_flags |= newFlags;
    body = d->MMD_bodyRef;
    d->MMD_bodyRef = 0;
    if (body)
	LMemFree(ConstructOptr(OptrToHandle(ref), body));
    d = MessageDesc(ref);
    d->MMD_bodyFormatId = a->MRA_bodyFormat.MDF_id;
    d->MMD_bodyFormatManuf = a->MRA_bodyFormat.MDF_manuf;
    d->MMD_bodyStorageId = a->MRA_bodyStorage.MS_id;
    d->MMD_bodyStorageManuf = a->MRA_bodyStorage.MS_manuf;
    e = StoreBody(ref, a);
    MessageDirty(ref);
    MessageUnlock(ref);
    UtilUpdateAdminFile();
    return e;
}

MailboxError MailboxChangeBodyFormat(MailboxMessage msg,
				     const MailboxChangeBodyFormatArgs *c)
{
    MailboxRegisterMessageArgs a;

    EC_ERROR_IF(!c->MCBFA_bodyRef, MAILBOX_NULL_BODY_REF);
    memset(&a, 0, sizeof(a));
    a.MRA_bodyStorage = c->MCBFA_bodyStorage;
    a.MRA_bodyFormat = c->MCBFA_bodyFormat;
    a.MRA_bodyRef = c->MCBFA_bodyRef;
    a.MRA_bodyRefLen = (word) c->MCBFA_bodyRefLen;
    a.MRA_flags = c->MCBFA_newBodyFlags;
    return ChangeBody(msg, &a, c->MCBFA_newBodyFlags);
}

MailboxError MailboxBodyReformatted(MailboxMessage msg,
				    MailboxDataFormat newFormat,
				    MailboxMessageFlags newBodyFlags)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);

    if (!d)
	return ME_INVALID_MESSAGE;
    d->MMD_bodyFormatId = newFormat.MDF_id;
    d->MMD_bodyFormatManuf = newFormat.MDF_manuf;
    d->MMD_flags &= ~(MMF_BODY_DATA_VOLATILE |
		      MMF_DELETE_BODY_AFTER_TRANSMISSION);
    d->MMD_flags |= newBodyFlags;
    MessageDirty(ref);
    MessageUnlock(ref);
    UtilUpdateAdminFile();
    return ME_SUCCESS;
}

/*
 * MailboxDeleteMessage: a message of the inbox is acknowledged (it leaves
 * the inbox), one of the outbox leaves it (the application object is told
 * through MSG_MA_BOX_CHANGED: Port32, no Main yet); then the message's own
 * reference goes, and with it the message.
 */
void MailboxDeleteMessage(MailboxMessage msg)
{
    VMFileHandle file = MailboxGetAdminFile();

    if (DBQCheckMember(file, AdminGetInbox(), msg))
	MailboxAcknowledgeMessageReceipt(msg);
    else if (DBQCheckMember(file, AdminGetOutbox(), msg)) {
	DBQRemove(file, AdminGetOutbox(), msg);
	UtilForceQueueMailboxApp(0, msg);
    }
    DBQFree(file, msg);
    UtilUpdateAdminFile();
}

/*
 * MailboxReplyToMessage: a message back to the one whose transData is the
 * transport (Port32: the reply address is built of the message's own
 * addresses, as MRBuildReplyAddress did).
 */
MailboxError MailboxReplyToMessage(MailboxReplyToMessageArgs *a,
				   MailboxMessage *msg)
{
    MailboxRegisterMessageArgs r;
    optr ref;
    MailboxMessageDesc *d;
    MailboxTransAddr *addrs;
    word count, i;
    MailboxError e;

    memset(&r, 0, sizeof(r));
    r.MRA_bodyStorage = a->MRTMA_bodyStorage;
    r.MRA_bodyFormat = a->MRTMA_bodyFormat;
    r.MRA_bodyRef = a->MRTMA_bodyRef;
    r.MRA_bodyRefLen = a->MRTMA_bodyRefLen;
    r.MRA_transData = a->MRTMA_transData;
    r.MRA_flags = a->MRTMA_flags;
    r.MRA_summary = a->MRTMA_summary;
    r.MRA_destApp = a->MRTMA_destApp;
    r.MRA_startBound = a->MRTMA_startBound;
    r.MRA_endBound = a->MRTMA_endBound;
    d = MessageLock(a->MRTMA_message, &ref);
    if (!d)
	return ME_INVALID_MESSAGE;
    /* the transport of the reply is the one stored as the transData of the
     * original (the asm kept it there: movdw MRA_transport, MMD_transData) */
    r.MRA_transport.MT_id = (word) d->MMD_transData;
    r.MRA_transport.MT_manuf = (word) (d->MMD_transData >> 16);
    r.MRA_transOption = d->MMD_transOption;
    if (!d->MMD_transAddrs) {
	MessageUnlock(ref);
	return ME_REPLY_ADDRESS_NOT_AVAILABLE;
    }
    {
	optr arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);

	count = ChunkArrayGetCount(arr);
	addrs = MBAlloc(count ? count * sizeof(*addrs) : 1);
	if (!addrs) {
	    MessageUnlock(ref);
	    return ME_NOT_ENOUGH_MEMORY;
	}
	for (i = 0; i < count; i++) {
	    MailboxInternalTransAddr *e2 = ChunkArrayElementToPtr(arr, i, NULL);
	    word len = e2->MITA_opaqueLen;
	    byte *opaque = MBAlloc(len + strlen((char *) MITA_OPAQUE(e2) + len) + 2);

	    memcpy(opaque, MITA_OPAQUE(e2), len);
	    strcpy((char *) opaque + len, (char *) MITA_OPAQUE(e2) + len);
	    addrs[i].MTA_transAddr = opaque;
	    addrs[i].MTA_transAddrLen = len;
	    addrs[i].MTA_userTransAddr = (char *) opaque + len;
	}
    }
    MessageUnlock(ref);
    r.MRA_transAddrs = addrs;
    r.MRA_numTransAddrs = count;
    e = MailboxRegisterMessage(&r, msg);
    for (i = 0; i < count; i++)
	MBFree((void *) addrs[i].MTA_transAddr);
    MBFree(addrs);
    return e;
}
