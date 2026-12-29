/*
 * irlapPXfer.c -- the information transfer of the primary station of the
 * IRLAP driver (irlapPXfer.asm: the states XMIT_P, RECV_P, RESET_WAIT_P,
 * RESET_CHECK_P, RESET_P, BUSY_P, BUSY_WAIT_P and PCLOSE and the default
 * handlers of RECV_P, RESET_P and BUSY_WAIT_P; Port32/ABI.md 13ig).  The
 * exchange of stations (XCHG_P, XWAIT_P) is not in it.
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

/* ---- NDM ---- */

static void
RecvUIFrameNDM(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUnitdataIndication(st, ev);
}

/* UnitdataRequestNDM: the packet is dropped if the line is busy */
static void
UnitdataRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_pendingData--;
    if (st->IS_status & ISS_MEDIA_BUSY) {
	return;
    }
    IrlapSendUnitdata(st, IRLAP_BROADCAST_CONNECTION_ADDR, ev,
		      (word) (ev->cx | 0x8000));
}

/* DataRequestNDM: no connection: the data is discarded */
static void
DataRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    st->IS_pendingData--;
    if ((short) st->IS_pendingConnectedData >= 1) {
	st->IS_pendingConnectedData--;
    }
}

/* ---- XMIT_P ---- */

static void
UnitdataRequestXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    byte al = st->IS_connAddr;

    st->IS_pendingData--;
    if (st->IS_status & ISS_SOCKET_CLIENT) {
	al |= IRLAP_BROADCAST_CONNECTION_ADDR;	/* keeps the C/R bit */
    }
    if (st->IS_pendingData != 0 && st->IS_window != 1) {
	IrlapSendUnitdata(st, al, ev, ev->cx);
	st->IS_window--;
	return;
    }
    IrlapStopPTimer(st);
    IrlapSendUnitdata(st, al, ev, (word) (ev->cx | 0x8000));
    st->IS_window = st->IS_remoteMaxWindows;
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RECV_P);
}

static void
DataRequestXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_pendingData--;
    st->IS_pendingConnectedData--;
    if (st->IS_pendingConnectedData != 0 && st->IS_window != 1) {
	IrlapSendDataWithPFbitClear(st, ev);
	return;
    }
    IrlapSendDataWithPFbitSet(st, ev);
    IrlapChangeState(st, IMS_RECV_P);
}

static void
ResetRequestXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopPTimer(st);
    IrlapSendSnrmPacket(st, st->IS_connFlags);
    st->IS_retryCount = 0;
    st->IS_status &= ~ISS_WARNED_USER;
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RESET_P);
}

/* DisconnectRequestXMIT_P (also RESET_WAIT_P, RESET_CHECK_P, BUSY_P) */
static void
DisconnectRequestXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUC_DISC_CMD | 0x10), NULL, 0);
    IrlapReleaseBufferedData(st);
    IrlapStatusIndication(st, ISIT_DISCONNECTED);
    IrlapStartFTimer(st);
    st->IS_retryCount = 0;
    st->IS_status &= ~(ISS_WARNED_USER | ISS_PENDING_DISCONNECT);
    IrlapChangeState(st, IMS_PCLOSE);
}

static void
LocalBusyDetectedXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_BUSY_P);
}

/* PTimerExpiredXMIT_P: nothing more to send: give the secondary the turn */
static void
PTimerExpiredXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendSFrame(st, (byte) (ISC_RR_CMD | 0x10));
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RECV_P);
}

/* ---- RECV_P ---- */

/* the window of the Ns that we can still take: after the poll the range
 * moves on (the loops of RecvIRspFRECV_P) */
static void
MoveNsRange(IrlapStation *st)
{
    int idx = (st->IS_vr >> 5) & 7, k;

    st->IS_store[idx].IW_flags &= ~IWF_NS_RANGE;
    for (k = 0; k < st->IS_maxWindows; k++) {
	idx = (idx + 1) & 7;
	st->IS_store[idx].IW_flags |= IWF_NS_RANGE;
    }
}

/* the I frame with the final bit */
static void
RecvIRspFRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    IrlapCheckRecoverFromBlocked(st);
    if (NS(c) != (byte) ((st->IS_vr >> 4) & 0x0e)) {
	/* unexpected Ns: poll again */
	IrlapUpdateNrReceived(st, c);
	IrlapSendSFrame(st, (byte) (ISC_RR_CMD | 0x10));
	IrlapStartFTimer(st);
	return;
    }
    if (NR(c) != (byte) (st->IS_vs << 4)) {
	/* expected Ns, unexpected Nr: take the data, resend the rest */
	IrlapDataIndication(st, ev);
	MoveNsRange(st);
	IncVr(st);
	IrlapUpdateNrReceived(st, c);
	IrlapResendRejFrames(st, c);
	IrlapStartFTimer(st);
	return;
    }
    IrlapStopFTimer(st);
    IrlapDataIndication(st, ev);
    MoveNsRange(st);
    IncVr(st);
    IrlapUpdateNrReceived(st, c);
    if (st->IS_pendingData == 0) {
	/* nothing to send: turn the link around now */
	PTimerExpiredXMIT_P(st, ev);
	return;
    }
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
RecvIRspNotFRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    if (NS(c) == (byte) ((st->IS_vr >> 4) & 0x0e)) {
	IrlapDataIndication(st, ev);
	st->IS_store[(st->IS_vr >> 5) & 7].IW_flags &= ~IWF_NS_RANGE;
	IncVr(st);
    }
    IrlapUpdateNrReceived(st, c);
}

static void
RecvInvalidSeqRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopAllTimers(st);
    IrlapResetIndication(st, IRIT_LOCAL);
    IrlapChangeState(st, IMS_RESET_WAIT_P);
}

static void
RecvUiRspNotFRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUnitdataIndication(st, ev);
}

static void
RecvUiRspFRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopFTimer(st);
    IrlapUnitdataIndication(st, ev);
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
RecvXidRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;	/* RenegotiateConnection: not supported by the asm either */
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
RecvRrRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev);

    IrlapCheckRecoverFromBlocked(st);
    st->IS_status &= ~ISS_REMOTE_BUSY;
    IrlapUpdateNrReceived(st, c);
    if (NR(c) == (byte) (st->IS_vs << 4)) {
	IrlapStopFTimer(st);
	IrlapStartPTimer(st);
	IrlapChangeState(st, IMS_XMIT_P);
	return;
    }
    IrlapResendRejFrames(st, c);
    IrlapStartFTimer(st);
}

static void
RecvRejRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapResendRejFrames(st, Ctrl(ev));
    IrlapStartFTimer(st);
}

static void
RecvSrejRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapResendSrejFrame(st, Ctrl(ev));
    IrlapStartFTimer(st);
}

static void
RecvRnrRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopFTimer(st);
    st->IS_status |= ISS_REMOTE_BUSY;
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
RecvFrmrRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopAllTimers(st);
    IrlapResetIndication(st, IRIT_LOCAL);
    IrlapChangeState(st, IMS_RESET_WAIT_P);
}

/* RecvRdRspRECV_P (also BUSY_WAIT_P): the secondary asks to disconnect */
static void
RecvRdRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUC_DISC_CMD | 0x10), NULL, 0);
    IrlapReleaseBufferedData(st);
    IrlapStartFTimer(st);
    st->IS_retryCount = 0;
    st->IS_status &= ~ISS_WARNED_USER;
    IrlapChangeState(st, IMS_PCLOSE);
}

static void
RecvRnrmRspRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopAllTimers(st);
    IrlapResetIndication(st, IRIT_REMOTE);
    IrlapSendSnrmPacket(st, st->IS_connFlags);
    IrlapInitConnectionState(st);
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RESET_P);
}

static void
LocalBusyDetectedRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_BUSY_WAIT_P);
}

/* the F timer in RECV_P and BUSY_WAIT_P (poll with RR or RNR): the retries,
 * the warning at N1, the disconnection at N2 */
static void
FTimerPoll(IrlapStation *st, byte poll, Boolean release)
{
    byte n = st->IS_retryCount;

    if (n != st->IS_retryN1 && n >= st->IS_retryN2) {
	IrlapApplyDefaultConnectionParams(st);
	IrlapDisconnectIndication(st, IC_CONNECTION_TIMEOUT_P);
	if (release) {
	    IrlapReleaseBufferedData(st);
	}
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    if (n == st->IS_retryN1) {
	IrlapStatusIndication(st, ISIT_BLOCKED);
	st->IS_status |= ISS_WARNED_USER;
    }
    IrlapSendSFrame(st, poll);
    IrlapStartFTimer(st);
    st->IS_retryCount++;
}

static void
FTimerExpiredRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    FTimerPoll(st, (byte) (ISC_RR_CMD | 0x10), TRUE);
}

static void
FTimerExpiredBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    FTimerPoll(st, (byte) (ISC_RNR_CMD | 0x10), FALSE);
}

/* DefaultHandlerRECV_P: a frame RECV_P has no event for: with a final bit
 * it turns the link around; a command is a conflict of primaries */
static Boolean
DefaultHandlerRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    byte c = Ctrl(ev), a = (byte) (ev->cx >> 8);

    if ((c & 0x03) == 0x03 || !(a & IAF_CRBIT)) {
	if (c & 0x10) {
	    IrlapStopFTimer(st);
	    IrlapStartPTimer(st);
	    IrlapChangeState(st, IMS_XMIT_P);
	}
	return FALSE;
    }
    IrlapApplyDefaultConnectionParams(st);
    IrlapDisconnectIndication(st, IC_PRIMARY_CONFLICT);
    IrlapChangeState(st, IMS_NDM);
    return FALSE;
}

/* ---- RESET ---- */

static void
ResetRequestRESET_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    if (st->IS_status & ISS_XMIT_FLAG) {
	IrlapSendSnrmPacket(st, 0);
    }
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RESET_P);
}

static void
RecvUaRspRESET_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopFTimer(st);
    IrlapInitConnectionState(st);
    IrlapResetConfirm(st);
    st->IS_status &= ~ISS_REMOTE_BUSY;
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
RecvDmRspRESET_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopFTimer(st);
    IrlapApplyDefaultConnectionParams(st);
    IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
    IrlapChangeState(st, IMS_NDM);
}

static void
FTimerExpiredRESET_P(IrlapStation *st, IrlapEvent *ev)
{
    if (st->IS_retryCount >= st->IS_retryN3) {
	IrlapApplyDefaultConnectionParams(st);
	IrlapDisconnectIndication(st, IC_CONNECTION_TIMEOUT_P);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    ResetRequestRESET_WAIT_P(st, ev);
    st->IS_retryCount++;
}

/* DefaultHandlerRESET_P: a response with the final bit: the SNRM again */
static Boolean
DefaultHandlerRESET_P(IrlapStation *st, IrlapEvent *ev)
{
    if (!((ev->cx >> 8) & IAF_CRBIT) && (Ctrl(ev) & 0x10)) {
	IrlapSendSnrmPacket(st, st->IS_connFlags);
	IrlapStartFTimer(st);
    }
    return FALSE;
}

/* ---- BUSY ---- */

static void
DataRequestBUSY_P(IrlapStation *st, IrlapEvent *ev)
{
    st->IS_pendingData--;
    st->IS_pendingConnectedData--;
    if (st->IS_window != 1) {
	IrlapSendDataWithPFbitClear(st, ev);
	return;
    }
    IrlapStopPTimer(st);
    IrlapSendDataWithPFbitClear(st, ev);
    IrlapSendSFrame(st, (byte) (ISC_RNR_CMD | 0x10));
    st->IS_window = st->IS_remoteMaxWindows;
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_BUSY_WAIT_P);
}

static void
LocalBusyClearedBUSY_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopPTimer(st);
    IrlapSendSFrame(st, (byte) (ISC_RR_CMD | 0x10));
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RECV_P);
}

static void
PTimerExpiredBUSY_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendSFrame(st, (byte) (ISC_RNR_CMD | 0x10));
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_BUSY_WAIT_P);
}

static void
Empty(IrlapStation *st, IrlapEvent *ev)
{
    (void) st;
    (void) ev;
}

static void
RecvIRspNotFBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapUpdateNrReceived(st, Ctrl(ev));
}

static void
RecvIRspFBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStartFTimer(st);
    IrlapUpdateNrReceived(st, Ctrl(ev));
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_BUSY_P);
}

static void
RecvUiRspFBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopFTimer(st);
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_BUSY_P);
}

static void
RecvRrRspBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStartFTimer(st);
    IrlapUpdateNrReceived(st, Ctrl(ev));
    st->IS_status &= ~ISS_REMOTE_BUSY;
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_BUSY_P);
}

static void
RecvRejRspBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    RecvRejRspRECV_P(st, ev);
    IrlapChangeState(st, IMS_BUSY_WAIT_P);
}

static Boolean
DefaultHandlerBUSY_WAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    if (Ctrl(ev) & 0x10) {
	IrlapStopFTimer(st);
	IrlapStartPTimer(st);
	IrlapChangeState(st, IMS_BUSY_P);
    }
    return FALSE;
}

/* ---- PCLOSE ---- */

static void
RecvUaRspPCLOSE(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapStopFTimer(st);
    IrlapApplyDefaultConnectionParams(st);
    IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
    IrlapChangeState(st, IMS_NDM);
}

static void
FTimerExpiredPCLOSE(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    if (st->IS_retryCount >= st->IS_retryN3) {
	IrlapApplyConnectionParameters(st);
	IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUC_DISC_CMD | 0x10), NULL, 0);
    IrlapStartFTimer(st);
    st->IS_retryCount++;
}

void
IrlapRegisterPXfer(void)
{
    IrlapRegisterAction("RecvUIFrameNDM", RecvUIFrameNDM);
    IrlapRegisterAction("UnitdataRequestNDM", UnitdataRequestNDM);
    IrlapRegisterAction("DataRequestNDM", DataRequestNDM);
    IrlapRegisterAction("DataRequestXMIT_P", DataRequestXMIT_P);
    IrlapRegisterAction("ResetRequestXMIT_P", ResetRequestXMIT_P);
    IrlapRegisterAction("DisconnectRequestXMIT_P", DisconnectRequestXMIT_P);
    IrlapRegisterAction("LocalBusyDetectedXMIT_P", LocalBusyDetectedXMIT_P);
    IrlapRegisterAction("PTimerExpiredXMIT_P", PTimerExpiredXMIT_P);
    IrlapRegisterAction("UnitdataRequestXMIT_P", UnitdataRequestXMIT_P);
    IrlapRegisterAction("LocalBusyDetectedRECV_P", LocalBusyDetectedRECV_P);
    IrlapRegisterAction("FTimerExpiredRECV_P", FTimerExpiredRECV_P);
    IrlapRegisterAction("RecvIRspNotFRECV_P", RecvIRspNotFRECV_P);
    IrlapRegisterAction("RecvIRspFRECV_P", RecvIRspFRECV_P);
    IrlapRegisterAction("RecvUiRspNotFRECV_P", RecvUiRspNotFRECV_P);
    IrlapRegisterAction("RecvUiRspFRECV_P", RecvUiRspFRECV_P);
    IrlapRegisterAction("RecvXidRspRECV_P", RecvXidRspRECV_P);
    IrlapRegisterAction("RecvRrRspRECV_P", RecvRrRspRECV_P);
    IrlapRegisterAction("RecvRejRspRECV_P", RecvRejRspRECV_P);
    IrlapRegisterAction("RecvSrejRspRECV_P", RecvSrejRspRECV_P);
    IrlapRegisterAction("RecvRnrRspRECV_P", RecvRnrRspRECV_P);
    IrlapRegisterAction("RecvFrmrRspRECV_P", RecvFrmrRspRECV_P);
    IrlapRegisterAction("RecvRdRspRECV_P", RecvRdRspRECV_P);
    IrlapRegisterAction("RecvRnrmRspRECV_P", RecvRnrmRspRECV_P);
    IrlapRegisterAction("RecvInvalidSeqRECV_P", RecvInvalidSeqRECV_P);
    IrlapRegisterAction("ResetRequestRESET_WAIT_P", ResetRequestRESET_WAIT_P);
    IrlapRegisterAction("FTimerExpiredRESET_P", FTimerExpiredRESET_P);
    IrlapRegisterAction("RecvUaRspRESET_P", RecvUaRspRESET_P);
    IrlapRegisterAction("RecvDmRspRESET_P", RecvDmRspRESET_P);
    IrlapRegisterAction("DataRequestBUSY_P", DataRequestBUSY_P);
    IrlapRegisterAction("LocalBusyClearedBUSY_P", LocalBusyClearedBUSY_P);
    IrlapRegisterAction("PTimerExpiredBUSY_P", PTimerExpiredBUSY_P);
    IrlapRegisterAction("FTimerExpiredBUSY_WAIT_P", FTimerExpiredBUSY_WAIT_P);
    IrlapRegisterAction("BusyClearedBUSY_WAIT_P", Empty);
    IrlapRegisterAction("RecvIRspNotFBUSY_WAIT_P", RecvIRspNotFBUSY_WAIT_P);
    IrlapRegisterAction("RecvIRspFBUSY_WAIT_P", RecvIRspFBUSY_WAIT_P);
    IrlapRegisterAction("RecvUiRspFBUSY_WAIT_P", RecvUiRspFBUSY_WAIT_P);
    IrlapRegisterAction("RecvRrRspBUSY_WAIT_P", RecvRrRspBUSY_WAIT_P);
    IrlapRegisterAction("RecvRejRspBUSY_WAIT_P", RecvRejRspBUSY_WAIT_P);
    IrlapRegisterAction("FTimerExpiredPCLOSE", FTimerExpiredPCLOSE);
    IrlapRegisterAction("RecvUaRspPCLOSE", RecvUaRspPCLOSE);
    IrlapDefaultHandlerTable[IMS_RECV_P] = DefaultHandlerRECV_P;
    IrlapDefaultHandlerTable[IMS_RESET_P] = DefaultHandlerRESET_P;
    IrlapDefaultHandlerTable[IMS_BUSY_WAIT_P] = DefaultHandlerBUSY_WAIT_P;
}
