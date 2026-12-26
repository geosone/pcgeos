/*
 * messageUtils.c -- after messageUtils.asm: locking a message, the cleanup
 * of a message that goes (its transport is told, its body is deleted, its
 * chunks are freed), the queue of messages, the enumeration of the
 * addresses, the integrity check of the body.
 *
 * A message is an item of the admin file (a DB item, a chunk of an lmem
 * block); MessageLock gives the pointer and the optr of the chunk (the
 * block's handle and the chunk), through which the other chunks of the
 * block (subject, body reference, addresses) are found.  The pointer moves
 * when a chunk of the block is allocated or resized: dereference the optr
 * again (MessageDesc).
 */
#include "mailboxInt.h"
#include <string.h>
#include <geosdriver.h>

MailboxMessageDesc *MessageLock(MailboxMessage msg, optr *ref)
{
    VMFileHandle file = MailboxGetAdminFile();

    if (!DBInfoUngrouped(file, msg, NULL))
	return NULL;
    return DBLockGetRefUngrouped(file, msg, ref);
}

void MessageDirty(optr ref)
{
    DBDirty(MessageDesc(ref));
}

void MessageUnlock(optr ref)
{
    DBUnlock(MessageDesc(ref));
}

Boolean MessageCheckIfValid(MailboxMessage msg)
{
    return DBInfoUngrouped(MailboxGetAdminFile(), msg, NULL);
}

/* the chunks of the descriptor that are freed with the message */
static const word mmdChunks[] = {
    offsetof(MailboxMessageDesc, MMD_subject),
    offsetof(MailboxMessageDesc, MMD_bodyRef),
    offsetof(MailboxMessageDesc, MMD_transAddrs),
};

static Boolean IsLocal(const MailboxMessageDesc *d)
{
    return d->MMD_transportManuf == 0 && d->MMD_transportId == GMTID_LOCAL;
}

/* The transport driver is told of the deletion (DR_MBTD_DELETE with the
 * transData); one that cannot be loaded is told when it is. */
static Boolean DelayedTransportNotify(word cx, word dx, GeodeHandle driver)
{
    DriverRegs regs;
    DMapDriverInfo *info = (DMapDriverInfo *) GeodeInfoDriver(driver);

    memset(&regs, 0, sizeof(regs));
    regs.DR_cx = ((dword) cx << 16) | dx;
    DriverCall(&info->DMDI_common, DR_MBTD_DELETE, &regs);
    return FALSE;
}

static void CleanupNotifyTransport(MailboxMessage msg, optr ref)
{
    MailboxMessageDesc *d = MessageDesc(ref);
    dword token, transData;
    GeodeHandle gh;
    GeodeLoadError err;

    if (IsLocal(d) || !d->MMD_transAddrs)
	return;
    token = MailboxMakeToken(d->MMD_transportId, d->MMD_transportManuf);
    transData = d->MMD_transData;
    if (MailboxLoadTransportDriverByToken(token, &err, &gh)) {
	DMapRegisterLoadCallback(AdminGetTransportDriverMap(), token,
				 DelayedTransportNotify,
				 (word) (transData >> 16), (word) transData);
	return;
    }
    {
	DriverRegs regs;
	DMapDriverInfo *info = (DMapDriverInfo *) GeodeInfoDriver(gh);

	memset(&regs, 0, sizeof(regs));
	regs.DR_cx = transData;
	/* the message is unlocked while the driver works on it */
	MessageUnlock(ref);
	DriverCall(&info->DMDI_common, DR_MBTD_DELETE, &regs);
	MessageLock(msg, &ref);
    }
    MailboxFreeDriver(gh);
}

/* The body is deleted later, when its data driver can be loaded: a copy
 * of the reference goes into an item of the admin file. */
static Boolean DelayedBodyDelete(word cx, word dx, GeodeHandle driver)
{
    VMFileHandle file = MailboxGetAdminFile();
    DBGroupAndItem item = ((dword) cx << 16) | dx;
    DriverRegs regs;
    DMapDriverInfo *info = (DMapDriverInfo *) GeodeInfoDriver(driver);
    void *ref = DBLockUngrouped(file, item);
    word size;
    Boolean failed;

    DBInfoUngrouped(file, item, &size);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = ref;
    regs.DR_cx = size;
    failed = DriverCall(&info->DMDI_common, DR_MBDD_DELETE_BODY, &regs);
    DBUnlock(ref);
    if (failed)
	return TRUE;			/* again at the next load */
    DBFreeUngrouped(file, item);
    return FALSE;
}

static void CleanupDelayBodyDelete(optr ref)
{
    MailboxMessageDesc *d = MessageDesc(ref);
    word size = LMemGetChunkSize(ConstructOptr(OptrToHandle(ref),
					       d->MMD_bodyRef));
    VMFileHandle file = MailboxGetAdminFile();
    DBGroupAndItem item = DBAllocUngrouped(file, size);
    void *p = DBLockUngrouped(file, item);
    dword token = MailboxMakeToken(d->MMD_bodyStorageId,
				   d->MMD_bodyStorageManuf);

    memcpy(p, MessageChunk(ref, MessageDesc(ref)->MMD_bodyRef), size);
    DBDirty(p);
    DBUnlock(p);
    DMapRegisterLoadCallback(AdminGetDataDriverMap(), token,
			     DelayedBodyDelete, (word) (item >> 16),
			     (word) item);
}

/* The body is deleted if the message says it should not outlive it
 * (MMF_DELETE_BODY_AFTER_TRANSMISSION, MMF_BODY_DATA_VOLATILE). */
void MUCleanupDeleteBody(optr ref)
{
    MailboxMessageDesc *d = MessageDesc(ref);
    GeodeHandle gh;
    GeodeLoadError err;
    DriverRegs regs;
    DMapDriverInfo *info;
    word size;

    if (!d->MMD_bodyRef ||
	!(d->MMD_flags & (MMF_DELETE_BODY_AFTER_TRANSMISSION |
			  MMF_BODY_DATA_VOLATILE)))
	return;
    if (MailboxLoadDataDriverByToken(MailboxMakeToken(d->MMD_bodyStorageId,
						      d->MMD_bodyStorageManuf),
				     &err, &gh)) {
	CleanupDelayBodyDelete(ref);
	return;
    }
    size = LMemGetChunkSize(ConstructOptr(OptrToHandle(ref), d->MMD_bodyRef));
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = MessageChunk(ref, d->MMD_bodyRef);
    regs.DR_cx = size;
    if (DriverCall(&info->DMDI_common, DR_MBDD_DELETE_BODY, &regs))
	CleanupDelayBodyDelete(ref);
    MailboxFreeDriver(gh);
}

/*
 * MessageCleanup: the DBQ cleanup routine of the messages: the transport
 * is told, the body deleted, the chunks (subject, body reference,
 * addresses) freed.
 */
void MessageCleanup(VMFileHandle file, DBGroupAndItem item)
{
    optr ref;
    MailboxMessageDesc *d;
    int i;

    (void) file;
    d = MessageLock(item, &ref);
    EC_ERROR_IF(!d, INVALID_DBQ_HANDLE);
    CleanupNotifyTransport(item, ref);
    MUCleanupDeleteBody(ref);
    d = MessageDesc(ref);
    if (!IsLocal(d) && d->MMD_transAddrs)
	OutboxCleanupAddresses(ref, ConstructOptr(OptrToHandle(ref),
					     d->MMD_transAddrs));
    for (i = (int) (sizeof(mmdChunks) / sizeof(mmdChunks[0])) - 1; i >= 0; i--) {
	word ch = *(word *) ((byte *) MessageDesc(ref) + mmdChunks[i]);

	if (ch)
	    LMemFree(ConstructOptr(OptrToHandle(ref), ch));
    }
    d = MessageDesc(ref);
    d->MMD_transportId = 0;
    d->MMD_transportManuf = 0;
    MessageDirty(ref);
    MessageUnlock(ref);
}

void MessageRegisterDBQRoutines(void)
{
    DBQRegisterRoutine(MBDBQR_MESSAGE_CLEANUP, (void *) MessageCleanup);
}

/* the queue of messages in the admin file */
VMBlockHandle MessageCreateQueue(word addRoutine)
{
    MessageRegisterDBQRoutines();
    return DBQCreate(MailboxGetAdminFile(), sizeof(MailboxMessageDesc),
		     MBDBQR_MESSAGE_CLEANUP, addRoutine);
}

typedef struct {
    MessageAddrCallback	*cb;
    void		*data;
    optr		msg;
} AddrEnumData;

static Boolean AddrEnumCallback(void *element, void *enumData)
{
    AddrEnumData *a = enumData;
    optr arr = ConstructOptr(OptrToHandle(a->msg),
			     MessageDesc(a->msg)->MMD_transAddrs);

    return a->cb(element, arr, a->msg, a->data);
}

/*
 * MessageAddrEnum: the callback for each address of the message (TRUE
 * stops); the message is locked meanwhile, so the callback must not do
 * much.  It dirties the message itself (MessageDirty) if it changes
 * something.  TRUE if the callback stopped.
 */
Boolean MessageAddrEnum(MailboxMessage msg, MessageAddrCallback *cb,
			void *data)
{
    optr ref;
    AddrEnumData a;
    Boolean stopped;

    if (!MessageLock(msg, &ref))
	return FALSE;
    if (!MessageDesc(ref)->MMD_transAddrs) {
	MessageUnlock(ref);
	return FALSE;
    }
    a.cb = cb;
    a.data = data;
    a.msg = ref;
    stopped = ChunkArrayEnum(ConstructOptr(OptrToHandle(ref),
					   MessageDesc(ref)->MMD_transAddrs),
			     &a, AddrEnumCallback);
    MessageUnlock(ref);
    return stopped;
}

/* MessageCheckBodyIntegrity: TRUE if the body is invalid (or there is none) */
Boolean MessageCheckBodyIntegrity(MailboxMessage msg)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    GeodeHandle gh;
    word mboxSize, appSize;
    DriverRegs regs;
    DMapDriverInfo *info;
    Boolean bad;

    if (!d)
	return TRUE;
    if (!d->MMD_bodyRef) {
	MessageUnlock(ref);
	return TRUE;
    }
    if (MessageLoadDataDriver((MailboxStorage) { d->MMD_bodyStorageId,
						 d->MMD_bodyStorageManuf },
			      &gh, &mboxSize, &appSize)) {
	MessageUnlock(ref);
	return TRUE;
    }
    info = (DMapDriverInfo *) GeodeInfoDriver(gh);
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = MessageChunk(ref, d->MMD_bodyRef);
    regs.DR_cx = LMemGetChunkSize(ConstructOptr(OptrToHandle(ref),
						d->MMD_bodyRef));
    bad = DriverCall(&info->DMDI_common, DR_MBDD_CHECK_INTEGRITY, &regs);
    MailboxFreeDriver(gh);
    MessageUnlock(ref);
    return bad;
}
