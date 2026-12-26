/*
 * outboxTransmitQ.c -- after outboxTransmitQ.asm: the queue of a transmit
 * thread.  The messages that go through the same transport (and option) are
 * sent by one thread; the addresses of a message that it is to send are
 * marked with the TalID of its queue (OTD_queuedID).  Here a message is
 * put on that queue (OutboxTransmitMessage), a whole queue of messages is
 * sorted by transport (OutboxTransmitMessageQueue) and the marks of the
 * addresses are changed with the notification of the application object
 * (OTQChangeAddressMarks).  _CONFIRM_AFTER_FIRST_FAILURE and
 * _OUTBOX_FEEDBACK are FALSE: OTQNotifyOfDelayIfFirstTime is not built.
 * Port32/ABI.md 13gj.
 */
#include <string.h>
#include "mailboxInt.h"

/* the application object is told which address of a message changed */
void OTQBoxChanged(MailboxMessage msg, word type, word address)
{
    MailboxAppMessage(MAM_BOX_CHANGED, msg >> 16, msg & 0xffff,
		      MABC_MAKE(type, TRUE, address), MAPP_FORCE_QUEUE);
}

/*
 * OTQGetTransport: the transport, option and medium of the first address
 * of the message that is marked with the TalID (FALSE if there is none)
 */
static Boolean OTQGetTransport(MailboxMessage msg, word talID,
			       MailboxTransport *transport, word *option,
			       word *medium)
{
    word idx;
    optr ref;
    MailboxMessageDesc *d;
    MailboxInternalTransAddr *a;

    if (!OUFindNextAddr(msg, talID, 0, &idx))
	return FALSE;
    d = MessageLock(msg, &ref);
    a = ChunkArrayElementToPtr(ConstructOptr(OptrToHandle(ref),
					     d->MMD_transAddrs), idx, NULL);
    memset(transport, 0, sizeof(*transport));
    transport->MT_id = d->MMD_transportId;
    transport->MT_manuf = d->MMD_transportManuf;
    *option = d->MMD_transOption;
    *medium = a->MITA_medium;
    MessageUnlock(ref);
    return TRUE;
}

#if ERROR_CHECK
typedef struct {
    word	talID;
    int		medium;		/* -1: none yet */
} OneMediumData;

static Boolean OneMediumCallback(void *element, void *data)
{
    OneMediumData *m = data;
    MailboxInternalTransAddr *a = element;

    if (a->MITA_addrList != m->talID)
	return FALSE;
    if (m->medium == -1)
	m->medium = a->MITA_medium;
    else
	EC_ERROR_IF(m->medium != a->MITA_medium,
		    ALL_ADDRESSES_MUST_BE_FOR_SAME_TRANSPORT_AND_MEDIUM);
    return FALSE;
}

/* the addresses marked all use the same medium (the transport is the
 * message's) */
static void OTQEnsureOnlyOneMedium(MailboxMessage msg, word talID)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    optr arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);

    if (talID & TID_ADDR_INDEX) {
	EC_ERROR_IF(!ChunkArrayElementToPtr(arr, talID & TID_NUMBER, NULL),
		    MUST_HAVE_AT_LEAST_ONE_MARKED_ADDRESS);
    } else {
	OneMediumData m;

	m.talID = talID;
	m.medium = -1;
	ChunkArrayEnum(arr, &m, OneMediumCallback);
	EC_ERROR_IF(m.medium == -1, MUST_HAVE_AT_LEAST_ONE_MARKED_ADDRESS);
    }
    MessageUnlock(ref);
}

/* the duplicates of an address are marked all the same (or none sent) */
static Boolean DupsMarkedCallback(MailboxInternalTransAddr *a, optr arr,
				  optr msg, void *data)
{
    word talID = *(word *) data, next;
    Boolean marked;

    (void) msg;
    if (MTF_STATE(a) == MAS_SENT || (a->MITA_flags & MTF_DUP_BIT))
	return FALSE;
    marked = a->MITA_addrList == talID;
    for (next = a->MITA_next; next != MITA_NIL; ) {
	MailboxInternalTransAddr *d = ChunkArrayElementToPtr(arr, next, NULL);

	if (MTF_STATE(d) != MAS_SENT)
	    EC_ERROR_IF((d->MITA_addrList == talID) != marked,
			ALL_DUPLICATES_NOT_MARKED_THE_SAME);
	next = d->MITA_next;
    }
    return FALSE;
}

static void OTQEnsureDupsAllMarked(MailboxMessage msg, word talID)
{
    if (!(talID & TID_ADDR_INDEX))
	MessageAddrEnum(msg, DupsMarkedCallback, &talID);
}
#endif

/*
 * OTQFindOrCreateThread: the thread for the transport, option and medium
 * (the table of the threads is locked afterwards, found or not); a new
 * one gets `talID' (or a new TalID) for its queued addresses.  NULL if
 * the thread could not be made.
 */
static OutboxThreadData *OTQFindOrCreateThread(MailboxTransport transport,
					       word option, word medium,
					       word talID)
{
    OutboxThreadData *d = OTFindThread(transport, option, medium);

    if (d)
	return d;
    d = OTCreateTransmitThread(OTrMain, 0);
    if (!d)
	return NULL;
    d->OTD_meta.MTD_transOption = option;
    d->OTD_medium = medium;
    d->OTD_meta.MTD_transport = transport;
    d->OTD_queuedID = talID ? talID : AdminAllocTALID();
    d->OTD_dbq = OTCreateQueue();
    return d;
}

typedef struct {
    word		newID;
    word		boxChange;	/* the type in bits 13-15, the outbox */
    MailboxMessage	msg;
    word		oldID;
} ChangeData;

static void MarkAddress(MailboxInternalTransAddr *a, ChangeData *c)
{
    /* MACT_x and MAS_x are the same numbers */
    a->MITA_addrList = c->newID;
    MTF_SET_STATE(a, c->boxChange >> 13);
}

static Boolean ChangeCallback(MailboxInternalTransAddr *a, optr arr, optr msg,
			      void *data)
{
    ChangeData *c = data;

    if (a->MITA_addrList != c->oldID)
	return FALSE;
    MarkAddress(a, c);
    MessageDirty(msg);
    if (!(a->MITA_flags & MTF_DUP_BIT))
	MailboxAppMessage(MAM_BOX_CHANGED, c->msg >> 16, c->msg & 0xffff,
			  c->boxChange | ChunkArrayPtrToElement(arr, a),
			  MAPP_FORCE_QUEUE);
    return FALSE;
}

/*
 * OTQChangeAddressMarks: the addresses of the message marked `oldID' are
 * marked `newID' and get the state of the box change type (MACT_*); the
 * application object is told of each (but not of a duplicate).  With
 * TID_ADDR_INDEX the address with that number and its duplicates are
 * meant (if they are not sent).
 */
void OTQChangeAddressMarks(MailboxMessage msg, word oldID, word newID,
			   word type)
{
    ChangeData c;

#if ERROR_CHECK
    OTQEnsureDupsAllMarked(msg, oldID);
#endif
    c.newID = newID;
    c.boxChange = MABC_MAKE(type, TRUE, 0);
    c.msg = msg;
    c.oldID = oldID;
    if (!(oldID & TID_ADDR_INDEX)) {
	MessageAddrEnum(msg, ChangeCallback, &c);
    } else {
	optr ref;
	MailboxMessageDesc *d = MessageLock(msg, &ref);
	optr arr;
	word number = oldID & TID_NUMBER, first = number;

	if (!d)
	    return;
	arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);
	for (;;) {
	    MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, number,
								 NULL);
	    word next;

	    EC_ERROR_IF(!a, INVALID_ADDRESS_NUMBER);
	    if (!a || MTF_STATE(a) == MAS_SENT)
		break;
	    EC_WARNING_IF(a->MITA_addrList, OVERWRITING_EXISTING_ADDRESS_MARK);
	    next = a->MITA_next;
	    MarkAddress(a, &c);
	    if (next == MITA_NIL)
		break;
	    number = next;
	}
	MessageDirty(ref);
	MessageUnlock(ref);
	MailboxAppMessage(MAM_BOX_CHANGED, msg >> 16, msg & 0xffff,
			  c.boxChange | first, MAPP_FORCE_QUEUE);
    }
}

/*
 * OTQAddOneMessage: the message to the queue of the thread: its addresses
 * marked `qTalID' are queued for it (`destID'); the message is put on the
 * queue unless it is there.
 */
static void OTQAddOneMessage(VMFileHandle file, VMBlockHandle queue,
			     word destID, MailboxMessage msg, word qTalID)
{
    OTQChangeAddressMarks(msg, qTalID, destID, MACT_QUEUED);
    if (!DBQCheckMember(file, queue, msg))
	DBQAdd(file, queue, msg);
}

/*
 * OutboxTransmitMessage: the addresses of the message marked `talID' (all
 * for one medium) are sent: they are queued for the thread of their
 * transport, which is made if there is none.
 */
MailboxError OutboxTransmitMessage(MailboxMessage msg, word talID)
{
    MailboxTransport transport;
    word option, medium;
    OutboxThreadData *d;
    MailboxError err = ME_SUCCESS;

#if ERROR_CHECK
    OTQEnsureOnlyOneMedium(msg, talID);
#endif
    if (!OTQGetTransport(msg, talID, &transport, &option, &medium)) {
	EC_WARNING(NO_MESSAGE_ADDRESS_MARKED_WITH_GIVEN_ID);
	return ME_CANNOT_ENQUEUE_MESSAGE;
    }
    d = OTQFindOrCreateThread(transport, option, medium, 0);
    if (!d)
	err = ME_UNABLE_TO_CREATE_TRANSMIT_THREAD;
    else
	OTQAddOneMessage(MailboxGetAdminFile(), d->OTD_dbq, d->OTD_queuedID,
			 msg, talID);
    MainThreadUnlock();
    return err;
}

/*
 * OTQGetFirstTransport: the transport, option and medium of the first
 * message of the queue that has an address marked `talID' (the messages
 * that have none are taken off the queue first: for a thread's queue
 * through OTrDequeue, which tells the driver).  FALSE if no message is
 * left.
 */
Boolean OTQGetFirstTransport(VMFileHandle file, VMBlockHandle queue,
			     word talID, Boolean dequeue,
			     MailboxTransport *transport, word *option,
			     word *medium)
{
    for (;;) {
	MailboxMessage msg = DBQGetItemNoRef(file, queue, 0);

	if (!msg)
	    return FALSE;
	if (OTQGetTransport(msg, talID, transport, option, medium))
	    return TRUE;
	if (dequeue)
	    OTrDequeue(file, queue, msg);
	else
	    DBQRemove(file, queue, msg);
    }
}

typedef struct {
    word		talID;
    word		newTalID;
    word		medium;
    MailboxTransport	transport;
    word		option;
} QueueData;

static Boolean QueueAddrCallback(MailboxInternalTransAddr *a, optr arr,
				 optr msg, void *data)
{
    QueueData *q = data;
    MailboxMessageDesc *d = MessageDesc(msg);

    (void) arr;
    if (a->MITA_addrList == q->talID && a->MITA_medium == q->medium &&
	d->MMD_transportId == q->transport.MT_id &&
	d->MMD_transportManuf == q->transport.MT_manuf &&
	d->MMD_transOption == q->option) {
	a->MITA_addrList = q->newTalID;
	MessageDirty(msg);
    }
    return FALSE;
}

static Boolean QueueCallback(VMFileHandle file, DBGroupAndItem item,
			     void *data)
{
    (void) file;
    MessageAddrEnum(item, QueueAddrCallback, data);
    return FALSE;
}

typedef struct {
    VMFileHandle	file;
    VMBlockHandle	destQ;
    word		destID;
    word		qTalID;
} DestData;

static Boolean DestCallback(VMFileHandle file, DBGroupAndItem item, void *data)
{
    DestData *dd = data;

    (void) file;
    OTQAddOneMessage(dd->file, dd->destQ, dd->destID, item, dd->qTalID);
    return FALSE;
}

/*
 * OutboxTransmitMessageQueue: the messages of the queue (a queue of the
 * caller; destroyed at the end) have addresses marked `talID' for their
 * transports.  For each transport in turn those addresses are sent: the
 * thread of the transport gets the messages.
 */
MailboxError OutboxTransmitMessageQueue(word talID, VMBlockHandle queue)
{
    VMFileHandle file = MailboxGetAdminFile();

    for (;;) {
	QueueData q;
	DestData dd;
	OutboxThreadData *d;
	MailboxTransport transport;
	word option, medium;

	if (!OTQGetFirstTransport(file, queue, talID, FALSE, &transport,
				  &option, &medium))
	    break;
	/* the addresses of this transport (medium and option) get a TalID
	 * of their own */
	q.talID = talID;
	q.newTalID = AdminAllocTALID();
	q.medium = medium;
	q.transport = transport;
	q.option = option;
	DBQEnum(file, queue, QueueCallback, &q);
	d = OTQFindOrCreateThread(transport, option, medium, q.newTalID);
	if (!d) {
	    MainThreadUnlock();
	    return ME_UNABLE_TO_CREATE_TRANSMIT_THREAD;
	}
	dd.file = file;
	dd.destQ = d->OTD_dbq;
	dd.destID = d->OTD_queuedID;
	dd.qTalID = q.newTalID;
	DBQEnum(file, queue, DestCallback, &dd);
	MainThreadUnlock();
    }
    DBQDestroy(file, queue);
    return ME_SUCCESS;
}

typedef struct {
    word	talID;
} CleanupData;

static Boolean CleanupCallback(VMFileHandle file, DBGroupAndItem item,
			       void *data)
{
    word talID = ((CleanupData *) data)->talID, idx;

    (void) file;
    while (OUFindNextAddr(item, talID, 0, &idx)) {
	optr ref;
	MailboxMessageDesc *d = MessageLock(item, &ref);
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(
	    ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), idx, NULL);

	a->MITA_addrList = 0;
	MessageDirty(ref);
	MessageUnlock(ref);
    }
    return FALSE;
}

/*
 * OutboxCleanupFailedTransmitQueue: the addresses marked `talID' in the
 * queue's messages are unmarked (the queue could not be sent); the queue
 * is destroyed.
 */
void OutboxCleanupFailedTransmitQueue(word talID, VMBlockHandle queue)
{
    VMFileHandle file = MailboxGetAdminFile();
    CleanupData c;

    c.talID = talID;
    DBQEnum(file, queue, CleanupCallback, &c);
    DBQDestroy(file, queue);
}

static Boolean FirstMarkCallback(MailboxInternalTransAddr *a, optr arr,
				 optr msg, void *data)
{
    word *talID = data;

    (void) arr; (void) msg;
    if (!*talID && a->MITA_addrList && MTF_STATE(a) != MAS_SENT) {
	*talID = a->MITA_addrList;
	return TRUE;
    }
    return FALSE;
}

/*
 * OutboxSendMessage: the user's Send for a message (what a panel or a
 * send dialog does): the addresses of the first mark it has, as above.
 */
MailboxError OutboxSendMessage(MailboxMessage msg)
{
    word talID = 0;

    (void) MessageAddrEnum(msg, FirstMarkCallback, &talID);
    if (!talID)
	return ME_CANNOT_ENQUEUE_MESSAGE;
    return OutboxTransmitMessage(msg, talID);
}
