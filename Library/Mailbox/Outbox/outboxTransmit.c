/*
 * outboxTransmit.c -- after outboxTransmit.asm: the thread that transmits.
 * One thread for each transport (and option); it takes the messages of its
 * queue (OTD_dbq) that have an address marked with the TalID of the queue
 * (OTD_queuedID), makes a batch of those that go to the same destination
 * (the addresses marked with its own TalID, OTD_xmitID), has the driver
 * prepare them, connect, transmit each and end the connection.  What goes
 * wrong comes with a reason that is stored in the address (and the
 * progress box).  The thread ends when its queue is empty; a driver that
 * cannot be loaded gives up the messages.
 *
 * The 16-bit thread keeps its variables in the frame of OTrMain (the
 * "inherit" of the asm): here they are the Tx structure.  An error returned
 * by the driver (carry set, in ax) is code and text here (DR_ax, and the
 * text of the reason in DR_farPtr, copied at once).  The dialogs (after a
 * cancel, after a lost connection) and the progress box are of the UI
 * layer (uiInterim.c until it comes).
 *
 * Not built: the variants of the 16-bit product that its constants switch
 * off: _TRANSMIT_THREADS_KEYED_BY_MEDIUM (OTrWaitForMedium,
 * OTrMaybeLoadNewTransportDriver), _QUERY_DELETE_AFTER_PERMANENT_ERROR,
 * _CONFIRM_AFTER_FIRST_FAILURE, _AUTO_RETRY_AFTER_TEMP_FAILURE.
 * Port32/ABI.md 13gj.
 */
#include <string.h>
#include "mailboxInt.h"

#define OTRF_CANCELED		0x08
#define OTRF_CONNECT_ERR	0x04
#define OTRF_PERMANENT		0x02
#define OTRF_CONNECTED		0x01

/* the destination of the batch: the address and what is needed to find
 * the messages that go to the same (the opaque bytes follow) */
typedef struct {
    MailboxTransport		OMA_transport;
    word			OMA_transOption;
    word			OMA_sigAddrBytes;
    MailboxInternalTransAddr	OMA_addr;
} OutboxMatchAddr;

typedef struct {
    word		cancelValue;	/* MailboxCancelAction; the cancel flag */
    word		dbq;
    MailboxTransport	transport;
    GeodeHandle		driver;
    MBTDInfoC		*info;
    word		xmitID, queuedID;
    word		transCaps;
    word		batchQ;
    OutboxMatchAddr	*thisAddr;
    word		thisConn;
    word		numPreped;
    word		curAddr;
    MailboxMessage	curMsg;
    word		reason;
    word		cancelID;
    word		flags;
    word		numFailures;
    dword		futureDeadline;
    optr		progress;
    const char		*errText;	/* of the driver's last error */
    word		errCode;
} Tx;

#define FILE_	MailboxGetAdminFile()

static Boolean DrvCall(Tx *t, word function, DriverRegs *r)
{
    return DriverCall(&t->info->MBTDI_common, function, r);
}

static const char *ErrText(const DriverRegs *r)
{
    return r->DR_farPtr ? (const char *) r->DR_farPtr : "";
}

/* ---------------------------------------------------------------------
 * the reasons
 * ------------------------------------------------------------------- */

static Boolean StoreReasonCallback(MailboxInternalTransAddr *a, optr arr,
				   optr msg, void *data)
{
    Tx *t = data;

    (void) arr;
    if (a->MITA_addrList != t->cancelID)
	return FALSE;
    a->MITA_reason = t->reason;
    if ((a->MITA_flags & MTF_TRIES_MASK) != MTF_INFINITY)
	a->MITA_flags++;
    MessageDirty(msg);
    return FALSE;
}

static Boolean StoreReasonQueueCallback(VMFileHandle file, DBGroupAndItem item,
					void *data)
{
    (void) file;
    MessageAddrEnum(item, StoreReasonCallback, data);
    return FALSE;
}

/*
 * OTrStoreReason: the text is why the addresses of the batch (of the
 * current message, or of all the messages of the queue with cancelID if
 * there is none) wait; each has one more try
 */
static void OTrStoreReason(Tx *t, const char *text)
{
    t->reason = ORStoreReason(text);
    if (t->curMsg) {
	t->cancelID = t->xmitID;
	MessageAddrEnum(t->curMsg, StoreReasonCallback, t);
    } else {
	DBQEnum(FILE_, t->dbq, StoreReasonQueueCallback, t);
    }
}

static void OTrStoreReasonAndReport(Tx *t, const char *text)
{
    OTrStoreReason(t, text);
    OutboxProgressSend(t->progress, OPM_SET_ERROR, 0, t->reason);
}

/* ---------------------------------------------------------------------
 * the end of a message that was not sent: the deadline moves on
 * ------------------------------------------------------------------- */

/*
 * OTrCancelMessagesCallback: the addresses of the message that are marked
 * `cancelID' are not marked any more (they exist; the driver says how long
 * it takes until the next try), and a window of transmission that is over
 * gets longer
 */
static Boolean OTrCancelMessagesCallback(VMFileHandle file, DBGroupAndItem msg,
					 void *data)
{
    Tx *t = data;
    word idx, minutes = OUTBOX_DEADLINE_EXTENSION, hours = 0;
    optr ref;
    MailboxMessageDesc *d;
    MailboxInternalTransAddr *a;
    TimerFileDateTime tt;
    dword now;

    (void) file;
    t->curMsg = msg;
    if (!OUFindNextAddr(msg, t->cancelID, 0, &idx))
	return FALSE;
    d = MessageLock(msg, &ref);
    a = ChunkArrayElementToPtr(ConstructOptr(OptrToHandle(ref),
					     d->MMD_transAddrs), idx, NULL);
    t->numFailures = a->MITA_flags & MTF_TRIES_MASK;
    MessageUnlock(ref);
    if (t->driver) {
	DriverRegs regs;

	memset(&regs, 0, sizeof(regs));
	regs.DR_cx = t->numFailures;
	if (!DrvCall(t, DR_MBTD_ESC_GET_DEADLINE_EXTENSION, &regs)) {
	    minutes = regs.DR_cx & 0xff;
	    hours = (regs.DR_cx >> 8) & 0xff;
	}
    }
    if (minutes >= 60) {
	hours += minutes / 60;
	minutes %= 60;
    }
    t->futureDeadline = UtilGetFutureFileDateTime(minutes, hours);
    OTQChangeAddressMarks(msg, t->cancelID, 0, MACT_EXISTS);
    d = MessageLock(msg, &ref);
    tt = TimerGetFileDateTime();
    now = ((dword) tt.TFDT_fileTime << 16) | tt.TFDT_fileDate;
    if (!OutboxFileDateTimeAfter(d->MMD_transWinClose, now)) {
	/* the window is over: it stays open a while longer */
	d->MMD_transWinClose = t->futureDeadline;
	d->MMD_flags &= ~MIMF_NOTIFIED_TRANS_WIN_CLOSE;
	MailboxAppMessage(MAM_START_NEXT_EVENT_TIMER, t->futureDeadline, 0, 0,
			  0);
    }
    MessageDirty(ref);
    MessageUnlock(ref);
    return FALSE;
}

static void OTrCancelMessages(Tx *t)
{
    DBQEnum(FILE_, t->dbq, OTrCancelMessagesCallback, t);
}

static void OTrCancelCurrentMessage(Tx *t)
{
    t->cancelID = t->xmitID;
    OTrCancelMessagesCallback(FILE_, t->curMsg, t);
}

/* ---------------------------------------------------------------------
 * the driver, the queue
 * ------------------------------------------------------------------- */

/*
 * OTrDequeue: the message leaves the queue; its transport driver is told
 * (if it can be loaded) that the message is done for now
 */
void OTrDequeue(VMFileHandle file, VMBlockHandle queue, MailboxMessage msg)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    MailboxTransport tr;
    GeodeLoadError err;
    GeodeHandle gh;

    memset(&tr, 0, sizeof(tr));
    tr.MT_id = d->MMD_transportId;
    tr.MT_manuf = d->MMD_transportManuf;
    MessageUnlock(ref);
    gh = MailboxLoadTransportDriver(tr, &err);
    if (gh) {
	DriverRegs regs;
	MBTDInfoC *info = (MBTDInfoC *) GeodeInfoDriver(gh);

	memset(&regs, 0, sizeof(regs));
	regs.DR_cx = msg;
	DriverCall(&info->MBTDI_common, DR_MBTD_DONE_WITH_TRANSPORT, &regs);
	MailboxFreeDriver(gh);
    }
    DBQRemove(file, queue, msg);
}

/* the queue's messages of the transport that cannot be loaded give up */
static void OTrNukeMessages(Tx *t)
{
    dword idx = 0;

    t->flags |= OTRF_PERMANENT;
    for (;;) {
	MailboxMessage msg = DBQGetItemNoRef(FILE_, t->dbq, idx);
	optr ref;
	MailboxMessageDesc *d;
	Boolean same;

	if (!msg)
	    break;
	d = MessageLock(msg, &ref);
	same = d->MMD_transportId == t->transport.MT_id &&
	       d->MMD_transportManuf == t->transport.MT_manuf;
	MessageUnlock(ref);
	if (!same) {
	    idx++;
	    continue;
	}
	t->curMsg = msg;
	/* the reason goes to the addresses that waited in the queue */
	t->reason = ORStoreReason(MailboxLocalString(MBS_CANNOT_LOAD_DRIVER));
	t->cancelID = t->queuedID;
	MessageAddrEnum(msg, StoreReasonCallback, t);
	OTrCancelMessagesCallback(FILE_, msg, t);
	DBQRemove(FILE_, t->dbq, msg);
    }
}

/* the driver of the thread's transport; TRUE if it cannot be loaded (the
 * messages are given up then) */
static Boolean OTrLoadTransportDriver(Tx *t)
{
    GeodeLoadError err;
    GeodeHandle gh = MailboxLoadTransportDriver(t->transport, &err);

    if (!gh) {
	OTrNukeMessages(t);
	return TRUE;
    }
    t->driver = gh;
    t->info = (MBTDInfoC *) GeodeInfoDriver(gh);
    t->transCaps = t->info->MBTDI_capabilities;
    return FALSE;
}

static void OTrSetupProgressBox(Tx *t)
{
    OutboxProgressArgs a;
    MainThreadData *m = MainThreadFindCurrentThread();
    OutboxThreadData *d = (OutboxThreadData *) m;

    a.OPA_showProgress = (t->transCaps & MBTC_REPORTS_PROGRESS) != 0;
    a.OPA_transport = m->MTD_transport;
    a.OPA_transOption = m->MTD_transOption;
    a.OPA_gen = m->MTD_gen;
    a.OPA_medium = OMGetMedium(d->OTD_medium);
    MainThreadUnlock();
    a.OPA_thread = (ThreadHandle) ThreadGetInfo(0, TGIT_THREAD_HANDLE);
    OutboxProgressSetup(t->progress, &a);
}

/* TRUE if the thread cannot start (no driver) */
static Boolean OTrSetup(Tx *t)
{
    MainThreadData *m;
    OutboxThreadData *d;
    MailboxTransport tr;
    word option, medium;
    Boolean first;

    t->flags = 0;
    t->cancelValue = MBX_CANCEL_NONE;
    m = MainThreadFindCurrentThread();
    m->MTD_cancelFlag = &t->cancelValue;
    MainThreadUnlock();
    t->thisAddr = NULL;
    t->progress = OutboxProgressCreate();
    t->xmitID = AdminAllocTALID();
    m = MainThreadFindCurrentThread();
    d = (OutboxThreadData *) m;
    m->MTD_progress = t->progress;
    d->OTD_xmitID = t->xmitID;
    t->queuedID = d->OTD_queuedID;
    t->dbq = d->OTD_dbq;
    MainThreadUnlock();
    first = OTQGetFirstTransport(FILE_, t->dbq, t->queuedID, TRUE, &tr,
				 &option, &medium);
    EC_ERROR_IF(!first, TRANSMIT_THREAD_STARTED_WITH_NOTHING_TO_DO);
    if (!first)
	return TRUE;
    t->transport = tr;
    if (OTrLoadTransportDriver(t))
	return TRUE;
    OTrSetupProgressBox(t);
    return FALSE;
}

/* ---------------------------------------------------------------------
 * the next destination
 * ------------------------------------------------------------------- */

/*
 * OTrFindSendableMessage: the first message of the queue that has an
 * address queued; its first such address is the destination of the next
 * batch (thisAddr).  Messages with no address queued are taken off the
 * queue.  FALSE if the queue is empty.
 */
static Boolean OTrFindSendableMessage(Tx *t)
{
    for (;;) {
	MailboxMessage msg = DBQGetItemNoRef(FILE_, t->dbq, 0);
	optr ref, arr;
	MailboxMessageDesc *d;
	word i, count;

	if (!msg) {
	    t->thisAddr = NULL;
	    return FALSE;
	}
	d = MessageLock(msg, &ref);
	arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);
	count = ChunkArrayGetCount(arr);
	for (i = 0; i < count; i++) {
	    MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, i, NULL);
	    OutboxMatchAddr *oma;

	    if (a->MITA_addrList != t->queuedID)
		continue;
	    oma = MBAlloc(sizeof(OutboxMatchAddr) + a->MITA_opaqueLen);
	    if (!oma) {
		MessageUnlock(ref);
		t->thisAddr = NULL;
		return FALSE;
	    }
	    memcpy(&oma->OMA_addr, a, sizeof(*a));
	    memcpy(MITA_OPAQUE(&oma->OMA_addr), MITA_OPAQUE(a),
		   a->MITA_opaqueLen);
	    memset(&oma->OMA_transport, 0, sizeof(oma->OMA_transport));
	    oma->OMA_transport.MT_id = d->MMD_transportId;
	    oma->OMA_transport.MT_manuf = d->MMD_transportManuf;
	    oma->OMA_transOption = d->MMD_transOption;
	    oma->OMA_sigAddrBytes = OMGetSigAddrBytes(a->MITA_medium,
						      oma->OMA_transport,
						      oma->OMA_transOption);
	    MessageUnlock(ref);
	    t->thisAddr = oma;
	    return TRUE;
	}
	MessageUnlock(ref);
	OTrDequeue(FILE_, t->dbq, msg);
    }
}

/* the messages with an address for the same destination join the batch:
 * their addresses (with the duplicates) get the thread's own TalID */
static Boolean OTrCreateBatchCallback(VMFileHandle file, DBGroupAndItem msg,
				      void *data)
{
    Tx *t = data;
    OutboxMatchAddr *oma = t->thisAddr;
    optr ref, arr;
    MailboxMessageDesc *d = MessageLock(msg, &ref);
    word i, count;
    int match = -1;

    arr = ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs);
    count = ChunkArrayGetCount(arr);
    for (i = 0; i < count; i++) {
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, i, NULL);

	if (a->MITA_addrList != t->queuedID)
	    continue;
	EC_ERROR_IF(MTF_STATE(a) == MAS_SENT,
		    WHY_IS_ADDR_LIST_NON_ZERO_WHEN_ADDRESS_HAS_BEEN_SENT);
	if (a->MITA_medium == oma->OMA_addr.MITA_medium &&
	    OUCompareAddresses(a, &oma->OMA_addr, oma->OMA_sigAddrBytes)) {
	    match = i;
	    break;
	}
    }
    if (match < 0) {
	MessageUnlock(ref);
	return FALSE;
    }
    /* DUPS_ALWAYS_TOGETHER: the duplicates follow the address */
    i = match;
    for (;;) {
	MailboxInternalTransAddr *a = ChunkArrayElementToPtr(arr, i, NULL);

	a->MITA_addrList = t->xmitID;
	if (a->MITA_next == MITA_NIL)
	    break;
	i = a->MITA_next;
    }
    DBQAdd(file, t->batchQ, msg);
    MessageDirty(ref);
    MessageUnlock(ref);
    return (t->transCaps & MBTC_SINGLE_MESSAGE) != 0;
}

static void OTrCreateBatch(Tx *t)
{
    t->batchQ = OTCreateQueue();
    DBQEnum(FILE_, t->dbq, OTrCreateBatchCallback, t);
}

/* ---------------------------------------------------------------------
 * prepare
 * ------------------------------------------------------------------- */

/* the driver prepares the address; 0 or the MBTDPrepareError */
static word OTrPrepareCallDriver(Tx *t, word addr)
{
    DriverRegs regs;
    optr ref;
    MailboxMessageDesc *d;
    MailboxInternalTransAddr *a;

    memset(&regs, 0, sizeof(regs));
    regs.DR_cx = t->curMsg;
    regs.DR_ax = addr;
    if (DrvCall(t, DR_MBTD_PREPARE_FOR_TRANSPORT, &regs))
	return regs.DR_ax ? (word) regs.DR_ax : MBTDPE_TRY_LATER;
    d = MessageLock(t->curMsg, &ref);
    a = ChunkArrayElementToPtr(ConstructOptr(OptrToHandle(ref),
					     d->MMD_transAddrs), addr, NULL);
    MTF_SET_STATE(a, MAS_READY);
    MessageDirty(ref);
    MessageUnlock(ref);
    OTQBoxChanged(t->curMsg, MACT_READY, addr);
    return 0;
}

static word OTrPrepareMessage(Tx *t, word addr)
{
    optr ref;
    MailboxMessageDesc *d = MessageLock(t->curMsg, &ref);
    MailboxInternalTransAddr *a = ChunkArrayElementToPtr(
	ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), addr, NULL);

    /* a transport that sends a message once does not want it prepared
     * again for the duplicates */
    if ((t->transCaps & MBTC_SINGLE_MESSAGE) && (a->MITA_flags & MTF_DUP_BIT)) {
	MessageUnlock(ref);
	return 0;
    }
    MTF_SET_STATE(a, MAS_PREPARING);
    MessageDirty(ref);
    MessageUnlock(ref);
    OTQBoxChanged(t->curMsg, MACT_PREPARING, addr);
    if (t->transCaps & MBTC_PREPARATION_NEEDS_FEEDBACK)
	OutboxProgressSend(t->progress, OPM_SET_PREPARING_MESSAGE, t->curMsg,
			   addr);
    return OTrPrepareCallDriver(t, addr);
}

/*
 * OTrPrepareBatch: the driver prepares every address of the batch.  One
 * that cannot be prepared leaves the batch: a message that cannot be sent
 * at all is reported to the user, one the user cancelled and one that lacks
 * room stay for later.  TRUE if there is something to send.
 */
static Boolean OTrPrepareBatch(Tx *t)
{
    dword idx = 0;

    t->numPreped = 0;
    for (;;) {
	MailboxMessage msg = DBQGetItemNoRef(FILE_, t->batchQ, idx);
	word err = 0, str, newID, type;

	if (!msg)
	    break;
	t->curMsg = msg;
	t->curAddr = 0;
	for (;;) {
	    word a;

	    if (!OUFindNextAddr(msg, t->xmitID, t->curAddr, &a))
		break;
	    t->curAddr = a;
	    err = OTrPrepareMessage(t, a);
	    t->curAddr++;
	    if (err)
		break;
	}
	if (!err) {
	    t->numPreped++;
	    idx++;
	    continue;
	}
	OTrStoreReasonAndReport(t, MailboxLocalString(MBS_COULDNT_PREPARE));
	t->flags |= OTRF_PERMANENT;
	str = MBS_MESSAGE_UNSENDABLE;
	newID = 0;
	type = MACT_EXISTS;
	if (err == MBTDPE_UNSENDABLE) {
	    /* the user is told, the message does not stay */
dequeue:
	    DBQAddRef(FILE_, msg);
	    MailboxAppMessage(MAM_NOTIFY_UNSENDABLE, msg >> 16, msg & 0xffff,
			      ((dword) t->xmitID << 16) | str, MAPP_CALL);
	} else {
	    t->flags &= ~OTRF_PERMANENT;
	    if (err == MBTDPE_USER_CANCELED) {
		t->flags |= OTRF_CANCELED;
	    } else {
		str = MBS_NOT_ENOUGH_DISK_SPACE;
		if (!t->numPreped)
		    goto dequeue;
		/* the ones prepared go; this one waits */
		newID = t->queuedID;
		type = MACT_QUEUED;
	    }
	}
	OTQChangeAddressMarks(msg, t->xmitID, newID, type);
	DBQRemove(FILE_, t->batchQ, msg);
    }
    return t->numPreped != 0;
}

/* ---------------------------------------------------------------------
 * connect, transmit
 * ------------------------------------------------------------------- */

/* TRUE if the connection could not be made (errCode, errText) */
static Boolean OTrConnect(Tx *t)
{
    DriverRegs regs;
    MailboxMessage msg = DBQGetItemNoRef(FILE_, t->batchQ, 0);
    word a = 0;

    t->flags &= ~OTRF_CONNECT_ERR;
    EC_ERROR_IF(!msg, NO_MESSAGES_LEFT_TO_SEND);
    t->curMsg = msg;
    if (!OUFindNextAddr(msg, t->xmitID, 0, &a)) {
	EC_ERROR(FIRST_MESSAGE_HAS_NO_XMIT_ADDR);
	a = 0;
    }
    OutboxProgressSend(t->progress, OPM_SET_CONNECTING, msg, a);
    if (t->flags & OTRF_CONNECTED)
	return FALSE;
    memset(&regs, 0, sizeof(regs));
    regs.DR_farPtr = MITA_OPAQUE(&t->thisAddr->OMA_addr);
    regs.DR_bx = t->thisAddr->OMA_addr.MITA_opaqueLen;
    regs.DR_ax = t->thisAddr->OMA_transOption;
    if (!DrvCall(t, DR_MBTD_CONNECT, &regs)) {
	t->flags |= OTRF_CONNECTED;
	t->thisConn = (word) regs.DR_si;
	return FALSE;
    }
    t->errCode = regs.DR_ax & 0x7fff;
    t->errText = ErrText(&regs);
    if (t->errCode == ME_USER_CANCELED)
	t->flags |= OTRF_CANCELED;
    return TRUE;
}

static Boolean OtherAddrCallback(MailboxInternalTransAddr *a, optr arr,
				 optr msg, void *data)
{
    Tx *t = data;

    (void) arr; (void) msg;
    if (MTF_STATE(a) == MAS_SENT || (a->MITA_flags & MTF_DUP_BIT))
	return FALSE;
    return a->MITA_addrList == t->xmitID || a->MITA_addrList == t->queuedID;
}

/* is there another message with an address to send (batch or queue)? */
static Boolean FindOtherCallback(VMFileHandle file, DBGroupAndItem msg,
				 void *data)
{
    Tx *t = data;

    (void) file;
    if (msg == t->curMsg)
	return FALSE;
    return MessageAddrEnum(msg, OtherAddrCallback, t);
}

/* the user cancelled the transmission of the current message: what to do
 * with the rest (a MailboxCancelAction) */
static word OTrHandleCancelation(Tx *t)
{
    Boolean other = DBQEnum(FILE_, t->dbq, FindOtherCallback, t);
    word action;

    /* its addresses wait again; then the cancel gives them the deadline */
    OTQChangeAddressMarks(t->curMsg, t->xmitID, t->queuedID, MACT_QUEUED);
    if (!other) {
	action = MBX_CANCEL_MESSAGE;
    } else {
	action = t->cancelValue;
	if (action == MBX_CANCEL_MESSAGE)
	    action = OutboxQueryCancelMessage(t->curMsg, t->queuedID)
		     ? MBX_CANCEL_MESSAGE : MBX_CANCEL_ALL;
    }
    t->cancelID = t->queuedID;
    OTrCancelMessagesCallback(FILE_, t->curMsg, t);
    t->cancelValue = MBX_CANCEL_NONE;
    return action;
}

static Boolean OTrReQueueCallback(VMFileHandle file, DBGroupAndItem msg,
				  void *data)
{
    Tx *t = data;

    (void) file;
    OTQChangeAddressMarks(msg, t->xmitID, t->queuedID, MACT_QUEUED);
    return FALSE;
}

/* the connection is gone: the user decides whether the batch is tried again */
static word OTrHandleLostConnection(Tx *t)
{
    if (OutboxQueryLostConnection(t->curMsg, t->curAddr | TID_ADDR_INDEX))
	DBQEnum(FILE_, t->dbq, OTrReQueueCallback, t);
    return MBX_CANCEL_CONNECT;
}

/* TRUE if the sending ended the connection or the thread (*action) */
static Boolean OTrSendMessageToAddress(Tx *t, word *action)
{
    DriverRegs regs;
    optr ref;
    MailboxMessageDesc *d = MessageLock(t->curMsg, &ref);
    MailboxInternalTransAddr *a = ChunkArrayElementToPtr(
	ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), t->curAddr, NULL);
    Boolean failed;

    EC_ERROR_IF(MTF_STATE(a) != MAS_READY, MESSAGE_NOT_READY_FOR_SENDING);
    MTF_SET_STATE(a, MAS_SENDING);
    MessageDirty(ref);
    MessageUnlock(ref);
    OTQBoxChanged(t->curMsg, MACT_SENDING, t->curAddr);
    /* the progress box shows it (and the application object is told again) */
    OTQBoxChanged(t->curMsg, MACT_SENDING, t->curAddr);
    OutboxProgressSend(t->progress, OPM_SET_MESSAGE, t->curMsg, t->curAddr);
    memset(&regs, 0, sizeof(regs));
    if (t->cancelValue) {
	t->errCode = ME_USER_CANCELED;
	t->errText = MailboxLocalString(MBS_USER_CANCELED);
	failed = TRUE;
    } else {
	regs.DR_cx = t->curMsg;
	regs.DR_ax = t->curAddr;
	regs.DR_si = t->thisConn;
	failed = DrvCall(t, DR_MBTD_TRANSMIT_MESSAGE, &regs);
	if (failed) {
	    t->errCode = regs.DR_ax & 0x7fff;
	    t->errText = ErrText(&regs);
	}
    }
    if (!failed) {
	word next;

	d = MessageLock(t->curMsg, &ref);
	a = ChunkArrayElementToPtr(ConstructOptr(OptrToHandle(ref),
						 d->MMD_transAddrs),
				   t->curAddr, NULL);
	MTF_SET_STATE(a, MAS_SENT);
	a->MITA_addrList = 0;
	EC_ERROR_IF(a->MITA_flags & MTF_DUP_BIT,
		    DUP_ADDRESS_SENT_BEFORE_ORIGINAL);
	next = a->MITA_next;
	if (next != MITA_NIL) {
	    /* the first duplicate is the original now */
	    MailboxInternalTransAddr *n = ChunkArrayElementToPtr(
		ConstructOptr(OptrToHandle(ref), d->MMD_transAddrs), next,
		NULL);

	    n->MITA_flags &= ~MTF_DUP_BIT;
	}
	OTQBoxChanged(t->curMsg, MACT_REMOVED, t->curAddr);
	MessageDirty(ref);
	MessageUnlock(ref);
	return FALSE;
    }
    if (t->errCode == ME_USER_CANCELED) {
	OTrStoreReason(t, t->errText);
	*action = OTrHandleCancelation(t);
    } else if (t->errCode == ME_LOST_CONNECTION) {
	OTrStoreReason(t, t->errText);
	*action = OTrHandleLostConnection(t);
    } else {
	OTrStoreReasonAndReport(t, t->errText);
	OTrCancelCurrentMessage(t);
	*action = MBX_CANCEL_MESSAGE;
    }
    return TRUE;
}

/* the addresses of the message are sent one after the other (the
 * addresses of the batch only); TRUE if the connection ends */
static Boolean OTrSendMessage(Tx *t, MailboxMessage msg, word *action)
{
    word idx;

    t->curAddr = 0;
    t->curMsg = msg;
    for (;;) {
	if (!OUFindNextAddr(msg, t->xmitID, t->curAddr, &idx))
	    break;
	t->curAddr = idx;
	if (OTrSendMessageToAddress(t, action))
	    return TRUE;
	t->curAddr++;
	if (t->transCaps & MBTC_SINGLE_MESSAGE) {
	    /* once is all: the other addresses wait again */
	    OTQChangeAddressMarks(msg, t->xmitID, t->queuedID, MACT_QUEUED);
	    break;
	}
    }
    OUDeleteMessageIfNothingUnsent(msg);
    return FALSE;
}

/* TRUE if a cancel ends the connection or the thread (*action) */
static Boolean OTrSendBatch(Tx *t, word *action)
{
    dword idx = 0;

    *action = MBX_CANCEL_NONE;
    for (;;) {
	MailboxMessage msg = DBQGetItemNoRef(FILE_, t->batchQ, idx);
	Boolean stop;

	if (!msg)
	    return FALSE;
	stop = OTrSendMessage(t, msg, action);
	idx++;
	if (stop && *action != MBX_CANCEL_MESSAGE)
	    return TRUE;
    }
}

/* the connection is closed; TRUE if the batch was cancelled so far that the
 * rest must be (*action) */
static Boolean OTrMakeAndSendBatch(Tx *t, word *action)
{
    t->flags &= ~OTRF_CANCELED;
    OTrCreateBatch(t);
    *action = MBX_CANCEL_NONE;
    if (!OTrPrepareBatch(t)) {
	*action = MBX_CANCEL_CONNECT;
	goto maybeEndConnect;
    }
    if (OTrConnect(t)) {
	t->flags |= OTRF_CONNECT_ERR;
	OTrStoreReasonAndReport(t, t->errText);
	*action = MBX_CANCEL_CONNECT;
	goto maybeEndConnect;
    }
    OTrSendBatch(t, action);
    if (!(t->transCaps & MBTC_CAN_PREPARE_WHILE_CONNECTED))
	goto endConnect;
    if (*action >= MBX_CANCEL_CONNECT)
	goto maybeEndConnect;
    /* the connection stays: the next batch for it */
    DBQDestroy(FILE_, t->batchQ);
    return FALSE;
maybeEndConnect:
    if (t->flags & OTRF_CONNECTED) {
endConnect:
	t->flags &= ~OTRF_CONNECTED;
	{
	    DriverRegs regs;

	    memset(&regs, 0, sizeof(regs));
	    regs.DR_si = t->thisConn;
	    DrvCall(t, DR_MBTD_END_CONNECT, &regs);
	}
    }
    MBFree(t->thisAddr);
    t->thisAddr = NULL;
    DBQDestroy(FILE_, t->batchQ);
    return *action >= MBX_CANCEL_CONNECT;
}

/* ---------------------------------------------------------------------
 * the thread
 * ------------------------------------------------------------------- */

/* OTrMain: the thread's main (OTCreateTransmitThread) */
word OTrMain(word value)
{
    Tx t;
    MainThreadData *d;
    word action, ackID;
    optr ackOD;

    (void) value;
    memset(&t, 0, sizeof(t));
    if (OTrSetup(&t)) {
	d = MainThreadFindCurrentThread();
	t.driver = 0;
	goto cancelAll;
    }
    for (;;) {
	/* the table of threads is locked while the queue is looked at, so
	 * that nobody can add a message to a thread that is about to end */
	d = MainThreadFindCurrentThread();
	EC_ERROR_IF(!d, TRANSMIT_THREAD_DATA_HAS_VANISHED);
	if (!OTrFindSendableMessage(&t))
	    goto transmitDone;
	MainThreadUnlock();
	for (;;) {
	    if (OTrMakeAndSendBatch(&t, &action)) {
		d = MainThreadFindCurrentThread();
		t.cancelID = t.xmitID;
		OTrCancelMessages(&t);
		if (action == MBX_CANCEL_ALL)
		    goto cancelAll;
		MainThreadUnlock();
		break;
	    }
	    if (!(t.flags & OTRF_CONNECTED))
		break;
	}
    }
cancelAll:
    t.cancelID = t.queuedID;
    OTrCancelMessages(&t);
transmitDone:
    {
	Boolean left = OTrFindSendableMessage(&t);

	EC_ERROR_IF(left, SENDABLE_MESSAGE_REMAINS_ON_QUEUE);
	if (left) {
	    MBFree(t.thisAddr);
	    t.thisAddr = NULL;
	}
    }
    if (t.driver)
	MailboxFreeDriver(t.driver);
    d->MTD_cancelFlag = NULL;
    OTExitThread((OutboxThreadData *) d, &ackID, &ackOD);
    return 0;
}

/* ---------------------------------------------------------------------
 * the numbers for the drivers
 * ------------------------------------------------------------------- */

typedef struct {
    word	xmitID, queuedID;
    word	inBatch, remaining;
} CountData;

static Boolean CountAddrCallback(MailboxInternalTransAddr *a, optr arr,
				 optr msg, void *data)
{
    CountData *c = data;

    (void) arr; (void) msg;
    if (MTF_STATE(a) == MAS_SENT)
	return FALSE;
    c->remaining++;
    if (a->MITA_addrList == c->xmitID ||
	(c->queuedID && a->MITA_addrList == c->queuedID))
	c->inBatch++;
    return FALSE;
}

static Boolean CountCallback(VMFileHandle file, DBGroupAndItem msg, void *data)
{
    (void) file;
    MessageAddrEnum(msg, CountAddrCallback, data);
    return FALSE;
}

/*
 * MailboxGetRemainingMessages: the addresses that are left in the batch
 * of the calling transmit thread (the one being sent included)
 */
word MailboxGetRemainingMessages(void)
{
    OutboxThreadData *d = (OutboxThreadData *) MainThreadFindCurrentThread();
    CountData c;

    c.xmitID = d->OTD_xmitID;
    c.queuedID = 0;
    c.inBatch = c.remaining = 0;
    DBQEnum(MailboxGetAdminFile(), d->OTD_dbq, CountCallback, &c);
    MainThreadUnlock();
    return c.inBatch;
}

/*
 * MailboxGetRemainingDestinations: what is left of the message: the
 * addresses in the batch or queued (high word), all unsent (low word)
 */
dword MailboxGetRemainingDestinations(MailboxMessage msg)
{
    OutboxThreadData *d = (OutboxThreadData *) MainThreadFindCurrentThread();
    CountData c;

    c.xmitID = d->OTD_xmitID;
    c.queuedID = d->OTD_queuedID;
    c.inBatch = c.remaining = 0;
    MainThreadUnlock();
    MessageAddrEnum(msg, CountAddrCallback, &c);
    return ((dword) c.inBatch << 16) | c.remaining;
}
