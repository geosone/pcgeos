/*
 * irlapMachine.c -- the station of the IRLAP driver: its initialisation,
 * the sending of frames, the event queue and the dispatch of the events to
 * the actions of the state tables (irlapUtil.asm: IrlapSendPacket and the
 * IrlapSend?Frame; irlapEvent.asm: IrlapEventLoop and IrlapCheckStateEvent;
 * irlapInitExit.asm: IrlapInitStation; irlapActions.asm:
 * ApplyDefaultConnectionParams, ApplyConnectionParameters,
 * InitConnectionState; Port32/ABI.md 13ig).
 *
 * The asm runs the machine in an event thread with a queue of messages and
 * takes the serial driver, the timers, the client's callback and HugeLMem
 * from the system; here the host is the IrlapEnv of the station, the queue
 * is the station's and IrlapRunEvents is the event thread's loop until the
 * queue is empty.  An action is a function of (station, event); an action
 * that keeps the frame of an external event sets ev->data to NULL (the asm
 * clears dx), else the frame is freed after the action.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

/* the actions of IrlapStateActionTable by position (irlapTables.asm) */
const char *const IrlapActionNames[147] = {
    "DiscoveryRequestNDM",
    "ConnectRequestNDM",
    "SniffRequestNDM",
    "DisconnectRequestNDM",
    "UnitdataRequestNDM",
    "DataRequestNDM",
    "EmptyHandler",
    "RecvDiscoveryXidCmdNDM",
    "RecvSniffXidRspNDM",
    "RecvSnrmCmdNDM",
    "RecvUIFrameNDM",
    "RecvUIFrameNDM",
    "RecvTestCmdNDM",
    "SlotTimerExpiredQUERY",
    "RecvDiscoveryXidRspQUERY",
    "QueryTimerExpiredREPLY",
    "RecvDiscoveryXidCmdREPLY",
    "ConnectResponseCONN",
    "DisconnectRequestCONN",
    "FTimerExpiredSETUP",
    "RecvSnrmCmdSETUP",
    "RecvUaRspSETUP",
    "RecvDmRspSETUP",
    "RecvDmRspSETUP",
    "RecvDmRspSETUP",
    "RecvDmRspSETUP",
    "DataRequestXMIT_P",
    "ResetRequestXMIT_P",
    "DisconnectRequestXMIT_P",
    "LocalBusyDetectedXMIT_P",
    "PTimerExpiredXMIT_P",
    "UnitdataRequestXMIT_P",
    "PrimaryRequestXMIT_P",
    "LocalBusyDetectedRECV_P",
    "FTimerExpiredRECV_P",
    "RecvIRspNotFRECV_P",
    "RecvIRspFRECV_P",
    "RecvUiRspNotFRECV_P",
    "RecvUiRspFRECV_P",
    "RecvXidRspRECV_P",
    "RecvRrRspRECV_P",
    "RecvRejRspRECV_P",
    "RecvSrejRspRECV_P",
    "RecvRnrRspRECV_P",
    "RecvFrmrRspRECV_P",
    "RecvRdRspRECV_P",
    "RecvRnrmRspRECV_P",
    "RecvInvalidSeqRECV_P",
    "RecvRxchgRECV_P",
    "ResetRequestRESET_WAIT_P",
    "DisconnectRequestXMIT_P",
    "ResetRequestRESET_WAIT_P",
    "DisconnectRequestXMIT_P",
    "FTimerExpiredRESET_P",
    "RecvUaRspRESET_P",
    "RecvDmRspRESET_P",
    "DataRequestBUSY_P",
    "DisconnectRequestXMIT_P",
    "LocalBusyClearedBUSY_P",
    "PTimerExpiredBUSY_P",
    "FTimerExpiredBUSY_WAIT_P",
    "BusyClearedBUSY_WAIT_P",
    "RecvIRspNotFBUSY_WAIT_P",
    "RecvIRspFBUSY_WAIT_P",
    "EmptyHandler",
    "RecvUiRspFBUSY_WAIT_P",
    "RecvUiRspFBUSY_WAIT_P",
    "RecvRrRspBUSY_WAIT_P",
    "RecvRejRspBUSY_WAIT_P",
    "RecvRrRspBUSY_WAIT_P",
    "RecvRdRspRECV_P",
    "FTimerExpiredPCLOSE",
    "RecvUaRspPCLOSE",
    "RecvUaRspPCLOSE",
    "DisconnectRequestXCHG_P",
    "PrimaryResponseXCHG_P",
    "PTimerExpiredXCHG_P",
    "FTimerExpiredXWAIT_P",
    "RecvRrCmdXWAIT_P",
    "RecvFrmrRspXWAIT_P",
    "RecvRdRspXWAIT_P",
    "RecvDiscCmdXWAIT_P",
    "DataRequestXMIT_S",
    "ResetRequestXMIT_S",
    "DisconnectRequestXMIT_S",
    "LocalBusyDetectedXMIT_S",
    "UnitdataRequestXMIT_S",
    "PrimaryRequestXMIT_S",
    "RecvRrCmdXMIT_S",
    "LocalBusyDetectedRECV_S",
    "WDTimerExpiredRECV_S",
    "RecvICmdNotPRECV_S",
    "RecvICmdPRECV_S",
    "RecvUiCmdNotPRECV_S",
    "RecvUiCmdPRECV_S",
    "RecvXidCmdRECV_S",
    "RecvRrCmdRECV_S",
    "RecvRejCmdRECV_S",
    "RecvSrejCmdRECV_S",
    "RecvRnrCmdRECV_S",
    "RecvDiscCmdRECV_S",
    "RecvSnrmCmdRECV_S",
    "RecvInvalidSeqRECV_S",
    "RecvTestCmdRECV_S",
    "RecvDiscCmdPERROR_S",
    "RecvDmRspPERROR_S",
    "ResetResponseRESET_CHECK_S",
    "DisconnectRequestRESET_CHECK_S",
    "WDTimerExpiredRESET_S",
    "RecvSnrmCmdRESET_S",
    "RecvDmCmdRESET_S",
    "RecvDmCmdRESET_S",
    "DataRequestBUSY_S",
    "LocalBusyClearedBUSY_S",
    "WDTimerExpiredBUSY_WAIT_S",
    "BusyClearedBUSY_WAIT_S",
    "RecvICmdNotPBUSY_WAIT_S",
    "RecvICmdPBUSY_WAIT_S",
    "RecvUiCmdNotPBUSY_WAIT_S",
    "RecvUiCmdPBUSY_WAIT_S",
    "RecvXidCmdBUSY_WAIT_S",
    "RecvRrCmdBUSY_WAIT_S",
    "RecvRejCmdBUSY_WAIT_S",
    "RecvRnrCmdBUSY_WAIT_S",
    "RecvDiscCmdRECV_S",
    "WDTimerExpiredSCLOSE",
    "RecvDiscCmdSCLOSE",
    "RecvDmRspSCLOSE",
    "RecvXchgCmdRXWAIT_S",
    "RecvDxchgRXWAIT_S",
    "RecvDiscCmdRXWAIT_S",
    "FTimerExpiredXWAIT_S",
    "RecvXchgCmdXWAIT_S",
    "RecvDiscCmdXWAIT_S",
    "RecvRdCmdXWAIT_S",
    "SenseTimerExpiredPOUT",
    "RecvDiscoveryXidCmdPOUT",
    "SniffTimerExpiredSNIFF",
    "RecvDiscoveryXidCmdSNIFF",
    "RecvSnrmCmdSNIFF",
    "SleepTimerExpiredSLEEP",
    "RecvSniffXidRspSCONN",
    "PTimerExpiredSSETUP",
    "RecvUaRspSSETUP",
    "RecvDmRspSSETUP",
    "DataRequestFLUSH_DATA",
    "StopFlushResponseFLUSH_DATA",
};

IrlapAction IrlapActionTable[147];
IrlapDefaultHandler IrlapDefaultHandlerTable[IMS_COUNT];

/* the action of a name is registered at all positions of that name */
void
IrlapRegisterAction(const char *name, IrlapAction fn)
{
    int i;

    for (i = 0; i < 147; i++) {
	if (strcmp(IrlapActionNames[i], name) == 0) {
	    IrlapActionTable[i] = fn;
	}
    }
}

static void
EmptyHandler(IrlapStation *st, IrlapEvent *ev)
{
    (void) st;
    (void) ev;
}

void
IrlapRegisterActions(void)
{
    static Boolean done;

    if (done) {
	return;
    }
    done = TRUE;
    IrlapRegisterAction("EmptyHandler", EmptyHandler);
    IrlapRegisterDiscovery();
    IrlapRegisterConnect();
    IrlapRegisterPXfer();
    IrlapRegisterSXfer();
    IrlapRegisterSXfer2();
    IrlapRegisterXchg();
    IrlapRegisterSniff();
}

void
IrlapFreeEvent(IrlapEvent *ev)
{
    if (ev->data) {
	free(ev->data);
	ev->data = NULL;
    }
}

void
IrlapChangeState(IrlapStation *st, IrlapMachineState s)
{
    st->IS_savedState = st->IS_state;
    st->IS_state = s;
}

/* the check of ApplyDefaultConnectionParams: the line at 9600 bps, 10
 * extra BOFs outside a connection, the retry counts, the test frame size */
void
IrlapApplyDefaultConnectionParams(IrlapStation *st)
{
    st->IS_baudRate = IRLAP_SB_9600;
    if (st->IS_env.setBaud) {
	st->IS_env.setBaud(st->IS_env.ctx, IRLAP_SB_9600);
    }
    st->IS_numBof = 10;
    st->IS_retryN1 = 3;
    st->IS_retryN2 = 5;
    st->IS_retryN3 = 4;
    st->IS_maxIFrameSizeIn = IRLAP_NDM_TEST_FRAME_SIZE;
    st->IS_status &= ~ISS_REMOTE_BUSY;
}

/* ApplyConnectionParameters: the negotiated line and the retry counts */
void
IrlapApplyConnectionParameters(IrlapStation *st)
{
    word n;

    if (st->IS_env.setBaud) {
	st->IS_env.setBaud(st->IS_env.ctx, st->IS_baudRate);
    }
    st->IS_numBof = st->IS_numBofComputed;
    n = st->IS_maxTurnAround ? (word) (st->IS_linkDisconnect / st->IS_maxTurnAround) : 0;
    st->IS_retryN1 = (byte) (n + 1);
    st->IS_retryN2 = (byte) n;
    st->IS_retryN3 = (byte) ((byte) n >> 1);
    if (st->IS_linkDisconnect > 3 * 60) {
	st->IS_retryN1 = st->IS_maxTurnAround ?
	    (byte) (3 * 60 / st->IS_maxTurnAround) : 0;
    }
}

void
IrlapInitConnectionState(IrlapStation *st)
{
    int i;
    int limit = IRLAP_MAX_WINDOWS - st->IS_maxWindows;

    st->IS_vs = 0;
    st->IS_vr = 0;
    st->IS_retryCount = 0;
    st->IS_window = st->IS_remoteMaxWindows;
    st->IS_status &= ~(ISS_REMOTE_BUSY | ISS_WARNED_USER);
    /* the first maxWindows windows are in the Ns range (the loop of the
     * asm counts from the last window down) */
    for (i = IRLAP_MAX_WINDOWS; i >= 1; i--) {
	IrlapWindow *w = &st->IS_store[IRLAP_MAX_WINDOWS - i];

	if (i > limit) {
	    w->IW_flags |= IWF_NS_RANGE;
	} else {
	    w->IW_flags &= ~IWF_NS_RANGE;
	}
    }
}

/* IrlapInitStation (without the threads and the .ini file: the host and the
 * glue do these): the default parameters, state NDM */
void
IrlapInitStation(IrlapStation *st, const IrlapEnv *env, dword devAddr)
{
    IrlapConnectionParams keep;

    IrlapRegisterActions();
    memset(st, 0, sizeof(*st));
    st->IS_env = *env;
    st->IS_devAddr = devAddr;
    IrlapDefaultConnectionParams(&keep);
    st->IS_connectionParams = keep;
    IrlapApplyDefaultConnectionParams(st);
    IrlapInitConnectionState(st);
    st->IS_sleepTime = IRLAP_SLEEP_TIMEOUT_TICKS;
    /* nothing was received yet: the line is not busy */
    st->IS_lastReceiptTime = (dword) (st->IS_env.getCount(st->IS_env.ctx) -
				      IRLAP_CHECK_BUSY_TICKS);
    st->IS_state = IMS_NDM;
}

/* IrlapCheckMediaBusy: something was received in the last 31 ticks */
Boolean
IrlapCheckMediaBusy(IrlapStation *st)
{
    dword now = st->IS_env.getCount(st->IS_env.ctx);

    return (Boolean) ((dword) (now - st->IS_lastReceiptTime) <
		      IRLAP_CHECK_BUSY_TICKS);
}

/* IrlapSendPacket: the minimum turnaround delay unless this frame does
 * without, then the frame to the line; TRUE if the write failed */
Boolean
IrlapSendPacket(IrlapStation *st, byte addr, byte ctrl, word seqInfo,
		const byte *data, word len)
{
    byte *buf;
    word size, n;
    Boolean failed;

    if (!(st->IS_extStatus & IES_MIN_TURNAROUND)) {
	st->IS_extStatus |= IES_MIN_TURNAROUND;
	if (st->IS_minTurnAround && st->IS_env.sleep) {
	    st->IS_env.sleep(st->IS_env.ctx, st->IS_minTurnAround);
	}
    }
    size = (word) (2 * ((word) len + 8) + st->IS_numBof + 8);
    buf = malloc(size);
    if (!buf) {
	return TRUE;
    }
    n = IrlapEncodeFrame(buf, size, st->IS_numBof,
			 (Boolean) !!(st->IS_status & ISS_SOCKET_CLIENT), addr,
			 ctrl, seqInfo, data, len);
    st->IS_cField = ctrl;
    failed = n == 0 || st->IS_env.write(st->IS_env.ctx, buf, n);
    free(buf);
    st->IS_recvCount = 0;
    return failed;
}

Boolean
IrlapSendUFrame(IrlapStation *st, byte addr, byte ctrl, const byte *data,
		word len)
{
    return IrlapSendPacket(st, addr, ctrl, 0, data, len);
}

/* IrlapSendSFrame: always Nr, no I field */
Boolean
IrlapSendSFrame(IrlapStation *st, byte cmd)
{
    return IrlapSendPacket(st, st->IS_connAddr, (byte) (st->IS_vr | cmd), 0,
			   NULL, 0);
}

void
IrlapStartTimer(IrlapStation *st, dword *slot, byte kind, word ticks)
{
    if (*slot) {
	st->IS_env.timerStop(st->IS_env.ctx, *slot);
    }
    *slot = st->IS_env.timerStart(st->IS_env.ctx, kind, ticks);
}

void
IrlapStopTimer(IrlapStation *st, dword *slot)
{
    dword t = *slot;

    *slot = 0;
    if (t) {
	st->IS_env.timerStop(st->IS_env.ctx, t);
    }
}

/* ---- the queue ---- */

void
IrlapPostEvent(IrlapStation *st, const IrlapEvent *ev)
{
    IrlapEventQueue *q = &st->IS_queue;

    if (q->count >= IRLAP_QUEUE_SIZE) {
	IrlapEvent drop = *ev;

	IrlapFreeEvent(&drop);	/* the queue of the asm is unbounded: not reached */
	return;
    }
    q->ev[(q->head + q->count) % IRLAP_QUEUE_SIZE] = *ev;
    q->count++;
}

void
IrlapPostEventFront(IrlapStation *st, const IrlapEvent *ev)
{
    IrlapEventQueue *q = &st->IS_queue;

    if (q->count >= IRLAP_QUEUE_SIZE) {
	IrlapEvent drop = *ev;

	IrlapFreeEvent(&drop);
	return;
    }
    q->head = (word) ((q->head + IRLAP_QUEUE_SIZE - 1) % IRLAP_QUEUE_SIZE);
    q->ev[q->head] = *ev;
    q->count++;
}

void
IrlapPostLocal(IrlapStation *st, word code, word cx, dword dxbp)
{
    IrlapEvent ev;

    memset(&ev, 0, sizeof(ev));
    ev.code = code;
    ev.cx = cx;
    ev.dxbp = dxbp;
    IrlapPostEvent(st, &ev);
}

void
IrlapPostTimer(IrlapStation *st, byte kind)
{
    IrlapPostLocal(st, (word) ((ILE_TIME_EXPIRE << 8) | kind), 0, 0);
}

/* a received frame: the event is the CR bit of the address and the control
 * field; the data is the part behind the control field (copied) */
void
IrlapPostFrame(IrlapStation *st, byte addr, byte ctrl, const byte *data,
	       word len)
{
    IrlapEvent ev;

    memset(&ev, 0, sizeof(ev));
    ev.code = (word) (((addr & IAF_CRBIT) << 8) | ctrl);
    ev.cx = (word) ((addr << 8) | ctrl);
    if (len) {
	ev.data = malloc(len);
	if (!ev.data) {
	    return;
	}
	memcpy(ev.data, data, len);
    }
    ev.dataSize = len;
    IrlapPostEvent(st, &ev);
    st->IS_lastReceiptTime = st->IS_env.getCount(st->IS_env.ctx);
}

static IrlapEvent
PopEvent(IrlapStation *st)
{
    IrlapEventQueue *q = &st->IS_queue;
    IrlapEvent ev = q->ev[q->head];

    q->head = (word) ((q->head + 1) % IRLAP_QUEUE_SIZE);
    q->count--;
    return ev;
}

/*
 * IrlapCheckStateEvent: the action of the event in the state.  Returns 0 if
 * the event was handled (and is to be freed), 1 if the state does not take
 * it (the event is kept for later).
 */
int
IrlapProcessEvent(IrlapStation *st, IrlapEvent *ev)
{
    word code = ev->code;
    int idx;

    idx = IrlapEventHandlerIndex(st, &code);
    if (idx == IRLAP_NOT_APPLICABLE) {
	return 1;
    }
    if (idx == IRLAP_DEFAULT_HANDLING) {
	byte ctrl = (byte) ev->cx;
	Boolean handled = FALSE;

	if (IrlapCheckForInvalidFrame(ctrl)) {
	    /* a secondary would reject the frame with FRMR (PrepareFrmrFrame,
	     * SendFrmrFrame: not ported yet) */
	} else if (IrlapDefaultHandlerTable[st->IS_state]) {
	    handled = !IrlapDefaultHandlerTable[st->IS_state](st, ev);
	}
	(void) handled;
	/* the frame is discarded either way: it is a turnaround */
	st->IS_recvCount = 0;
	return 0;
    }
    ev->code = code;
    if (IrlapActionTable[idx]) {
	IrlapActionTable[idx](st, ev);
    }
    /* an event with the P/F bit turns the link around: frames may be
     * received again (the asm tests the event word's bit for all events) */
    if (code & 0x0010) {
	st->IS_recvCount = 0;
    }
    return 0;
}

/*
 * The event thread's loop until the queue is empty: an event the state
 * does not take is put aside and comes back to the front of the queue
 * after the next event that is handled.  Returns the number of handled
 * events.
 */
word
IrlapRunEvents(IrlapStation *st)
{
    IrlapEventQueue *q = &st->IS_queue;
    word handled = 0;

    while (q->count && !(st->IS_extStatus & IES_DETACHED)) {
	IrlapEvent ev = PopEvent(st);

	st->IS_extStatus &= ~IES_MIN_TURNAROUND;
	if (IrlapProcessEvent(st, &ev)) {
	    if (q->nPending < IRLAP_QUEUE_SIZE) {
		q->pending[q->nPending++] = ev;
	    } else {
		IrlapFreeEvent(&ev);
	    }
	    continue;
	}
	IrlapFreeEvent(&ev);
	handled++;
	/* the pending events return to the front, in their order */
	while (q->nPending) {
	    q->head = (word) ((q->head + IRLAP_QUEUE_SIZE - 1) % IRLAP_QUEUE_SIZE);
	    q->ev[q->head] = q->pending[--q->nPending];
	    q->count++;
	}
    }
    return handled;
}

/* a local event with a block of data (the asm's HugeLMem buffer in dx:bp) */
void
IrlapPostLocalData(IrlapStation *st, word code, word cx, dword dxbp,
		   const void *data, word len)
{
    IrlapPostLocalDataEx(st, code, cx, dxbp, data, len, FALSE);
}

/* urgent: at the front of the queue */
void
IrlapPostLocalDataEx(IrlapStation *st, word code, word cx, dword dxbp,
		     const void *data, word len, Boolean front)
{
    IrlapEvent ev;

    memset(&ev, 0, sizeof(ev));
    ev.code = code;
    ev.cx = cx;
    ev.dxbp = dxbp;
    /* the requests of the client count as pending until they are taken */
    if (code == ((ILE_REQUEST << 8) | IRV_DATA)) {
	st->IS_pendingData++;
	st->IS_pendingConnectedData++;
    } else if (code == ((ILE_REQUEST << 8) | IRV_UNIT_DATA)) {
	st->IS_pendingData++;
    }
    if (len) {
	ev.data = malloc(len);
	if (!ev.data) {
	    return;
	}
	memcpy(ev.data, data, len);
    }
    ev.dataSize = len;
    if (front) {
	IrlapPostEventFront(st, &ev);
    } else {
	IrlapPostEvent(st, &ev);
    }
}

/* the F timer (StartFTimer, StopFTimer of irlapActions.asm): 500 ms */
void
IrlapStartFTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_fTimer, ITEV_F, IRLAP_NORMAL_FTIMER_TIMEOUT);
}

void
IrlapStopFTimer(IrlapStation *st)
{
    st->IS_retryCount = 0;
    IrlapStopTimer(st, &st->IS_fTimer);
}

/* InitializeNegotiationParams: the parameters of the .ini file */
void
IrlapInitializeNegotiationParams(IrlapStation *st)
{
    if (st->IS_env.getParams) {
	st->IS_env.getParams(st->IS_env.ctx, &st->IS_connectionParams);
    } else {
	IrlapDefaultConnectionParams(&st->IS_connectionParams);
    }
}

/* StatusIndication: a notification of the system and the client's callback */
void
IrlapStatusIndication(IrlapStation *st, word type)
{
    IrlapIndication ind;

    memset(&ind, 0, sizeof(ind));
    ind.type = NII_STATUS_INDICATION;
    ind.status = type;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* DisconnectIndication: both timers stop; the unacked data of the transfer
 * layer comes with its port */
void
IrlapDisconnectIndication(IrlapStation *st, word condition)
{
    IrlapIndication ind;

    IrlapStatusIndication(st, ISIT_DISCONNECTED);
    IrlapStopTimer(st, &st->IS_pTimer);
    IrlapStopTimer(st, &st->IS_fTimer);
    IrlapUnackedFrame un[IRLAP_MAX_WINDOWS];
    memset(&ind, 0, sizeof(ind));
    ind.type = NII_DISCONNECT_INDICATION;
    ind.condition = condition;
    /* the unacknowledged data (not after a failed set-up or a busy line):
     * from the first valid window before Vs on up to Vs */
    if (condition != IC_CONNECTION_FAILURE && condition != IC_MEDIA_BUSY) {
	int i = ((st->IS_vs >> 1) - 1) & 7, first = -1, k, n = 0;

	if (st->IS_store[i].IW_flags & IWF_VALID) {
	    for (k = 0; k < IRLAP_MAX_WINDOWS; k++) {
		first = i;
		i = (i - 1) & 7;
		if (!(st->IS_store[i].IW_flags & IWF_VALID)) {
		    break;
		}
	    }
	    i = first;
	    while (n < IRLAP_MAX_WINDOWS && (st->IS_store[i].IW_flags & IWF_VALID)) {
		un[n].data = st->IS_store[i].IW_buf;
		un[n].size = st->IS_store[i].IW_size;
		un[n].seqInfo = st->IS_store[i].IW_seqInfo;
		n++;
		i = (i + 1) & 7;
	    }
	}
	ind.nUnacked = (word) n;
	ind.unacked = un;
    }
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* IrlapFreeStation: what the station holds (the frames of the window, the
 * kept SNRM, the discovery log, the events still in the queue) */
void
IrlapFreeStation(IrlapStation *st)
{
    int i;

    if (st->IS_remoteSnrmFrame) {
	free(st->IS_remoteSnrmFrame);
	st->IS_remoteSnrmFrame = NULL;
    }
    if (st->IS_discoveryLogBlock) {
	free(st->IS_discoveryLogBlock);
	st->IS_discoveryLogBlock = NULL;
    }
    for (i = 0; i < IRLAP_MAX_WINDOWS; i++) {
	if (st->IS_store[i].IW_buf) {
	    free(st->IS_store[i].IW_buf);
	    st->IS_store[i].IW_buf = NULL;
	}
    }
    while (st->IS_queue.count) {
	IrlapEvent ev = PopEvent(st);

	IrlapFreeEvent(&ev);
    }
}
