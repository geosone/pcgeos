/*
 * adminFix.c -- after the AdminFixFile part of adminInit.asm: after a
 * crash the admin file is made consistent.  Every queue (a huge array) in
 * the file is looked at: the messages in them are counted once more by a
 * temporary queue that finds each (a message that is in no real queue is
 * freed with it), the references of the media are counted anew, queues that
 * are not the inbox, outbox or a transmit thread's go, and the Inbox and
 * Outbox repair their own.
 *
 * VMInfoVMChain, with which the 16-bit version drops a huge array whose
 * blocks are damaged (and makes the inbox or outbox queue anew), is not in
 * the Port32 kernel: the chains are taken as they are.
 */
#include "mailboxInt.h"

/* a message that was not yet counted: its references are one (the queue's own
 * is added by the one that owns it), the flags of the notification are
 * forgotten, its media are referenced */
static Boolean FixRefCountsCallback(VMFileHandle file, DBGroupAndItem item,
				    void *data)
{
    VMBlockHandle temp = *(VMBlockHandle *) data;

    if (!DBQCheckMember(file, temp, item)) {
	optr ref;
	MailboxMessageDesc *d = MessageLock(item, &ref);
	Boolean local;

	d->MMD_dbqData.DBQD_refCount = 1;
	d->MMD_flags &= ~(MIMF_NOTIFIED_TRANS_WIN_OPEN |
			  MIMF_NOTIFIED_TRANS_WIN_CLOSE);
	if (d->MMD_transAddrs)
	    UtilFixChunkArray(ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs));
	local = d->MMD_transportManuf == 0 && d->MMD_transportId == GMTID_LOCAL;
	MessageDirty(ref);
	MessageUnlock(ref);
	if (!local)
	    OutboxMediaAddRefForMsg(item);
	DBQAdd(file, temp, item);
    }
    DBQAddRef(file, item);
    return FALSE;
}

static void FixRefCounts(VMFileHandle file, VMBlockHandle temp)
{
    VMBlockHandle b = 0;

    while ((b = VMFind(file, b, SVMID_HA_DIR_ID)) != 0) {
	UtilFixHugeArray(file, b);
	if (DBQCheckIsDBQ(file, b) && b != temp)
	    DBQEnum(file, b, FixRefCountsCallback, &temp);
    }
}

/* queues that are neither the inbox, the outbox nor the temporary one */
static void NukeUnneededDBQs(VMFileHandle file, VMBlockHandle temp)
{
    VMBlockHandle outbox = AdminGetOutbox(), inbox = AdminGetInbox();
    VMBlockHandle b = 0;

    while ((b = VMFind(file, b, SVMID_HA_DIR_ID)) != 0) {
	if (b == outbox || b == inbox || b == temp)
	    continue;
	if (DBQCheckIsDBQ(file, b))
	    DBQDestroy(file, b);
    }
}

/* a message that only the temporary queue and the real one (the count of
 * the references the fix gave) hold is only in the real queue */
static Boolean FixFileCallback(VMFileHandle file, DBGroupAndItem item,
			       void *data)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(item, &ref);
    Boolean two;

    (void) data;
    EC_ERROR_IF(d->MMD_dbqData.DBQD_refCount < 2, DBQ_REF_COUNT_UNDERFLOW);
    two = d->MMD_dbqData.DBQD_refCount == 2;
    MessageUnlock(ref);
    if (two)
	DBQDelRef(file, item);
    return FALSE;
}

void AdminFixFile(void)
{
    VMFileHandle file = MailboxGetAdminFile();
    VMBlockHandle temp;

    OutboxMediaInitRefCounts();
    temp = MessageCreateQueue(DBQ_NO_ADD_ROUTINE);
    FixRefCounts(file, temp);
    OutboxMediaDecRefCounts();
    NukeUnneededDBQs(file, temp);
    DBQEnum(file, temp, FixFileCallback, NULL);
    DBQDestroy(file, temp);
    OutboxFix();
    InboxFix();
}
