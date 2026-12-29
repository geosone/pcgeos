/*
 * irlapSXfer.c -- the information transfer of the secondary station of the
 * IRLAP driver (irlapSXfer.asm: the states XMIT_S and RECV_S with the timer;
 * Port32/ABI.md 13ig).  Not yet: the states RESET_S, RESET_CHECK_S, BUSY_S,
 * BUSY_WAIT_S, SCLOSE and ERROR_S, the FRMR frame and the exchange of
 * stations.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

#define IncVr(st)	((st)->IS_vr = (byte) (((st)->IS_vr + 0x20) & 0xe0))
#define NS(c)		((byte) ((c) & 0x0e))
#define NR(c)		((byte) ((c) & 0xe0))

static byte
Ctrl(const IrlapEvent *ev)
{
    return (byte) ev->cx;
}

/* the window of the Ns that can be taken, moved on by one frame */
static void
MoveNsRange(IrlapStation *st, Boolean poll)
{
    int idx = (st->IS_vr >> 5) & 7, k;

    st->IS_store[idx].IW_flags &= ~IWF_NS_RANGE;
    if (poll) {
	for (k = 0; k < st->IS_maxWindows; k++) {
	    idx = (idx + 1) & 7;
	    st->IS_store[idx].IW_flags |= IWF_NS_RANGE;
	}
    }
}

/* StartWDTimer: the primary has to poll again within the turnaround time */
void
IrlapStartWDTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_WD, st->IS_maxTurnAround);
}

static void
StopWDTimer(IrlapStation *st)
{
    st->IS_retryCount = 0;
    IrlapStopTimer(st, &st->IS_pTimer);
}

static void
SendRrRsp(IrlapStation *st)
{
    IrlapSendSFrame(st, (byte) (ISR_RR_RSP | 0x10));
    IrlapStartWDTimer(st);
}

/* ---- XMIT_S ---- */

static void
UnitdataRequestXMIT_S(IrlapStation *st, IrlapEvent *ev)
{
    byte al = st->IS_connAddr;

    st->IS_pendingData--;
    if (st->IS_status & ISS_SOCKET_CLIENT) {
	al |= IRLAP_BROADCAST_CONNECTION_ADDR;
    }
    if (st->IS_pendingData != 0 && st->IS_window != 1) {
	IrlapSendUnitdata(st, al, ev, ev->cx);
	st->IS_window--;
	return;
    }
    IrlapSendUnitdata(st, al, ev, (word) (ev->cx | 0x8000));
    st->IS_window = st->IS_remoteMaxWindows;
    IrlapStartWDTimer(st);
    IrlapChangeState(st, IMS_RECV_S);
}

static void
DataRequestXMIT_S(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_pendingData--;
    st->IS_pendingConnectedData--;
    if (st->IS_pendingData != 0 && st->IS_window != 1) {
	IrlapSendDataWithPFbitClear(st, ev);
	return;
    }
    IrlapSendDataWithPFbitSet(st, ev);
    IrlapStartWDTimer(st);
    IrlapChangeState(st, IMS_RECV_S);
}

static void
DisconnectRequestXMIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_RD_RSP | 0x10), NULL, 0);
    IrlapReleaseBufferedData(st);
    IrlapStatusIndication(st, ISIT_DISCONNECTED);
    IrlapStartWDTimer(st);
    st->IS_status &= ~ISS_PENDING_DISCONNECT;
    IrlapChangeState(st, IMS_SCLOSE);
}

static void
LocalBusyDetectedXMIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_BUSY_S);
}

/* ---- RECV_S ---- */

/* the I frame with the poll bit */
static void
RecvICmdPRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    IrlapCheckRecoverFromBlocked(st);
    st->IS_retryCount = 0;
    st->IS_status |= ISS_CONNECTION_CONFIRMED;
    if (NR(c) != (byte) (st->IS_vs << 4)) {
	/* Ns expected, Nr not: take the data, resend the rejected frames */
	IrlapDataIndication(st, ev);
	MoveNsRange(st, TRUE);
	IncVr(st);
	IrlapUpdateNrReceived(st, c);
	IrlapResendRejFrames(st, c);
	IrlapStartWDTimer(st);
	return;
    }
    if (NS(c) != (byte) ((st->IS_vr >> 4) & 0x0e)) {
	IrlapUpdateNrReceived(st, c);
	SendRrRsp(st);
	return;
    }
    IrlapDataIndication(st, ev);
    MoveNsRange(st, TRUE);
    IncVr(st);
    IrlapUpdateNrReceived(st, c);
    StopWDTimer(st);
    if (st->IS_pendingData != 0) {
	IrlapChangeState(st, IMS_XMIT_S);
	return;
    }
    SendRrRsp(st);
}

static void
RecvICmdNotPRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    IrlapCheckRecoverFromBlocked(st);
    st->IS_status |= ISS_CONNECTION_CONFIRMED;
    if (NS(c) == (byte) ((st->IS_vr >> 4) & 0x0e)) {
	IrlapDataIndication(st, ev);
	MoveNsRange(st, FALSE);
	IncVr(st);
    }
    IrlapUpdateNrReceived(st, c);
    IrlapStartWDTimer(st);
}

static void
RecvUiCmdNotPRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUnitdataIndication(st, ev);
    IrlapStartWDTimer(st);
}

static void
RecvUiCmdPRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUnitdataIndication(st, ev);
    if ((st->IS_status & ISS_PENDING_DISCONNECT)
	|| (st->IS_pendingData != 0 && !(st->IS_status & ISS_REMOTE_BUSY))) {
	StopWDTimer(st);
	IrlapChangeState(st, IMS_XMIT_S);
	return;
    }
    IrlapSendSFrame(st, (byte) (ISR_RR_RSP | 0x10));
}

static void
RecvRrCmdRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    st->IS_retryCount = 0;
    IrlapCheckRecoverFromBlocked(st);
    st->IS_status |= ISS_CONNECTION_CONFIRMED;
    st->IS_status &= ~ISS_REMOTE_BUSY;
    IrlapUpdateNrReceived(st, c);
    if (NR(c) != (byte) (st->IS_vs << 4)) {
	IrlapResendRejFrames(st, c);
	IrlapStartWDTimer(st);
	return;
    }
    if (st->IS_status & ISS_PENDING_DISCONNECT) {
	StopWDTimer(st);
	IrlapChangeState(st, IMS_XMIT_S);
	return;
    }
    StopWDTimer(st);
    if (!(st->IS_status & ISS_YIELD_DATA_XMIT) && st->IS_pendingData != 0) {
	IrlapChangeState(st, IMS_XMIT_S);
	return;
    }
    SendRrRsp(st);
}

static void
RecvRejCmdRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_retryCount = 0;
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapResendRejFrames(st, Ctrl(ev));
    IrlapStartWDTimer(st);
}

static void
RecvSrejCmdRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_retryCount = 0;
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapResendSrejFrame(st, Ctrl(ev));
    IrlapStartWDTimer(st);
}

static void
RecvRnrCmdRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_retryCount = 0;
    st->IS_status |= ISS_REMOTE_BUSY;
    IrlapUpdateNrReceived(st, Ctrl(ev));
    SendRrRsp(st);
}

static void
RecvDiscCmdRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_UA_RSP | 0x10), NULL, 0);
    IrlapApplyDefaultConnectionParams(st);
    IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
    IrlapReleaseBufferedData(st);
    IrlapChangeState(st, IMS_NDM);
}

static void
LocalBusyDetectedRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_BUSY_WAIT_S);
}

/* the retries of the primary's silence: the warning at N1, the
 * disconnection at N2 */
static void
WDTimerExpiredRECV_S(IrlapStation *st, IrlapEvent *ev)
{
    byte n = st->IS_retryCount;

    (void) ev;
    if (n != st->IS_retryN1 && n >= st->IS_retryN2) {
	IrlapApplyDefaultConnectionParams(st);
	IrlapDisconnectIndication(st, IC_CONNECTION_TIMEOUT_S);
	IrlapReleaseBufferedData(st);
	st->IS_retryCount = 0;
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    if (n == st->IS_retryN1) {
	IrlapStatusIndication(st, ISIT_BLOCKED);
	st->IS_status |= ISS_WARNED_USER;
    }
    st->IS_retryCount++;
    IrlapStartWDTimer(st);
}

void
IrlapRegisterSXfer(void)
{
    IrlapRegisterAction("UnitdataRequestXMIT_S", UnitdataRequestXMIT_S);
    IrlapRegisterAction("DataRequestXMIT_S", DataRequestXMIT_S);
    IrlapRegisterAction("DisconnectRequestXMIT_S", DisconnectRequestXMIT_S);
    IrlapRegisterAction("LocalBusyDetectedXMIT_S", LocalBusyDetectedXMIT_S);
    IrlapRegisterAction("RecvICmdPRECV_S", RecvICmdPRECV_S);
    IrlapRegisterAction("RecvICmdNotPRECV_S", RecvICmdNotPRECV_S);
    IrlapRegisterAction("RecvUiCmdNotPRECV_S", RecvUiCmdNotPRECV_S);
    IrlapRegisterAction("RecvUiCmdPRECV_S", RecvUiCmdPRECV_S);
    IrlapRegisterAction("RecvRrCmdRECV_S", RecvRrCmdRECV_S);
    IrlapRegisterAction("RecvRejCmdRECV_S", RecvRejCmdRECV_S);
    IrlapRegisterAction("RecvSrejCmdRECV_S", RecvSrejCmdRECV_S);
    IrlapRegisterAction("RecvRnrCmdRECV_S", RecvRnrCmdRECV_S);
    IrlapRegisterAction("RecvDiscCmdRECV_S", RecvDiscCmdRECV_S);
    IrlapRegisterAction("LocalBusyDetectedRECV_S", LocalBusyDetectedRECV_S);
    IrlapRegisterAction("WDTimerExpiredRECV_S", WDTimerExpiredRECV_S);
}
