/*
 * irlapXchg.c -- the exchange of the primary and secondary role of the IRLAP
 * driver (irlapXchg.asm: PrimaryRequest, the XCHG_P/XWAIT_P states of the
 * primary and RXWAIT_S/XWAIT_S of the secondary, SwitchToPrimary/Secondary,
 * random backoff, PrimaryIndication/Confirm; Port32/ABI.md 13ig).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

static void
PrimaryNotify(IrlapStation *st, int type, word flags)
{
    IrlapIndication ind;

    memset(&ind, 0, sizeof(ind));
    ind.type = type;
    ind.flags = flags;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

static void
SwitchToSecondary(IrlapStation *st)
{
    IrlapStopAllTimers(st);
    st->IS_connAddr &= (byte) ~IAF_CRBIT;
    IrlapChangeState(st, IMS_RECV_S);
    IrlapStartWDTimer(st);
}

static void
SwitchToPrimary(IrlapStation *st)
{
    IrlapStopAllTimers(st);
    st->IS_connAddr |= IAF_CRBIT;
    IrlapChangeState(st, IMS_XMIT_P);
    IrlapStartPTimer(st);
}

/* PerformRecvAction: the frame is handled again in the new state: an event
 * at the front of the queue */
static void
PerformRecvAction(IrlapStation *st, IrlapEvent *ev)
{
    IrlapEvent again = *ev;

    again.code = (word) (((ev->cx >> 8) & IAF_CRBIT) << 8 | (ev->cx & 0xff));
    ev->data = NULL;				/* the new event owns it */
    IrlapPostEventFront(st, &again);
}

static void
PerformRandomBackoff(IrlapStation *st)
{
    word t = (word) (IrlapGenerateRandom8(MAX_RANDOM_BACKOFF) + MIN_RANDOM_BACKOFF);

    if (st->IS_env.sleep) {
	st->IS_env.sleep(st->IS_env.ctx, t);
    }
}

static void
SendUCmd(IrlapStation *st, byte ctrl)
{
    IrlapSendUFrame(st, st->IS_connAddr, ctrl, NULL, 0);
}

/* the poll of the new primary: RR as a command */
static void
SendRrCmdPoll(IrlapStation *st)
{
    IrlapSendPacket(st, (byte) (st->IS_connAddr | IAF_CRBIT),
		    (byte) (st->IS_vr | ISC_RR_CMD | 0x10), 0, NULL, 0);
}

/* ---- primary ---- */

static void
PrimaryRequestXMIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    PrimaryNotify(st, NII_PRIMARY_CONFIRM, 0);
}

static void
RecvRxchgRECV_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    PrimaryNotify(st, NII_PRIMARY_INDICATION, 0);
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_XCHG_P);
}

static void
PrimaryResponseXCHG_P(IrlapStation *st, IrlapEvent *ev)
{
    if (ev->cx & PXF_DENIED) {
	SendUCmd(st, (byte) (IUC_DXCHG | 0x10));
	IrlapChangeState(st, IMS_RECV_P);
    } else {
	SendUCmd(st, (byte) (IUC_XCHG | 0x10));
	IrlapChangeState(st, IMS_XWAIT_P);
    }
    IrlapStopPTimer(st);
    IrlapStartFTimer(st);
}

static void
DisconnectRequestXCHG_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopPTimer(st);
    DisconnectRequestXMIT_P(st, ev);
}

static void
RecvRrCmdXWAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopFTimer(st);
    IrlapUpdateNrReceived(st, (byte) ev->cx);
    /* deviation: the asm sends it with the primary address (C/R set), which
     * the new primary would take for a command */
    IrlapSendPacket(st, (byte) (st->IS_connAddr & ~IAF_CRBIT),
		    (byte) (st->IS_vr | ISR_RR_RSP | 0x10), 0, NULL, 0);
    SwitchToSecondary(st);
}

static void
RecvFrmrRspXWAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_XMIT_P);
}

static void
FTimerExpiredXWAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    byte n = st->IS_retryCount;

    (void) ev;
    if (n >= st->IS_retryN2) {
	IrlapApplyDefaultConnectionParams(st);
	IrlapDisconnectIndication(st, IC_CONNECTION_TIMEOUT_P);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    PerformRandomBackoff(st);
    if (n == st->IS_retryN1) {
	IrlapStatusIndication(st, ISIT_BLOCKED);
    }
    SendUCmd(st, (byte) (IUC_XCHG | 0x10));
    IrlapStartFTimer(st);
    st->IS_retryCount++;
}

static Boolean
DefaultHandlerXWAIT_P(IrlapStation *st, IrlapEvent *ev)
{
    if ((ev->cx >> 8) & IAF_CRBIT) {
	IrlapStopFTimer(st);
	SwitchToSecondary(st);
	PerformRecvAction(st, ev);
	return FALSE;
    }
    if (ev->cx & 0x10) {
	SendUCmd(st, (byte) (IUC_XCHG | 0x10));
	IrlapStartFTimer(st);
	st->IS_retryCount = 0;
    }
    return FALSE;
}

/* ---- secondary ---- */

static void
PrimaryRequestXMIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_RXCHG | 0x10), NULL, 0);
    st->IS_retryCount = 0;
    IrlapChangeState(st, IMS_RXWAIT_S);
}

static void
RecvXchgCmdRXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    SendRrCmdPoll(st);
    PrimaryNotify(st, NII_PRIMARY_CONFIRM, 0);
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_XWAIT_S);
}

static void
RecvDxchgRXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    PrimaryNotify(st, NII_PRIMARY_CONFIRM, PXF_DENIED);
    IrlapChangeState(st, IMS_XMIT_S);
}

static void
RecvDiscCmdRXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_UA_RSP | 0x10), NULL, 0);
    IrlapReleaseBufferedData(st);
    IrlapApplyDefaultConnectionParams(st);
    IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
    IrlapChangeState(st, IMS_NDM);
}

static Boolean
DefaultHandlerRXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    if (!(ev->cx & 0x10) || !((ev->cx >> 8) & IAF_CRBIT)) {
	return FALSE;
    }
    if (st->IS_retryCount >= st->IS_retryN4) {
	PrimaryNotify(st, NII_PRIMARY_CONFIRM, PXF_DENIED);
	st->IS_retryCount = 0;
	IrlapChangeState(st, IMS_XMIT_S);
	return FALSE;
    }
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_RXCHG | 0x10), NULL, 0);
    st->IS_retryCount++;
    return FALSE;
}

static void
RecvXchgCmdXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    SendRrCmdPoll(st);
    IrlapStartFTimer(st);
    st->IS_retryCount = 0;
}

static void
FTimerExpiredXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    byte n = st->IS_retryCount;

    (void) ev;
    if (n >= st->IS_retryN2) {
	IrlapApplyDefaultConnectionParams(st);
	IrlapDisconnectIndication(st, IC_CONNECTION_TIMEOUT_S);
	return;				/* the asm stays in the state */
    }
    PerformRandomBackoff(st);
    if (n == st->IS_retryN1) {
	IrlapStatusIndication(st, ISIT_BLOCKED);
    }
    /* the asm sends the RR command code as a U frame control (a quirk) */
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (ISC_RR_CMD | 0x10), NULL, 0);
    IrlapStartFTimer(st);
    st->IS_retryCount++;
}

static Boolean
DefaultHandlerXWAIT_S(IrlapStation *st, IrlapEvent *ev)
{
    if (!((ev->cx >> 8) & IAF_CRBIT)) {
	IrlapStopFTimer(st);
	SwitchToPrimary(st);
	st->IS_retryCount = 0;
	PerformRecvAction(st, ev);
    }
    return FALSE;
}

void
IrlapRegisterXchg(void)
{
    IrlapRegisterAction("PrimaryRequestXMIT_P", PrimaryRequestXMIT_P);
    IrlapRegisterAction("RecvRxchgRECV_P", RecvRxchgRECV_P);
    IrlapRegisterAction("PrimaryResponseXCHG_P", PrimaryResponseXCHG_P);
    IrlapRegisterAction("DisconnectRequestXCHG_P", DisconnectRequestXCHG_P);
    IrlapRegisterAction("PTimerExpiredXCHG_P", PTimerExpiredXMIT_P);
    IrlapRegisterAction("RecvRrCmdXWAIT_P", RecvRrCmdXWAIT_P);
    IrlapRegisterAction("RecvFrmrRspXWAIT_P", RecvFrmrRspXWAIT_P);
    IrlapRegisterAction("RecvRdRspXWAIT_P", RecvRdRspRECV_P);
    IrlapRegisterAction("RecvDiscCmdXWAIT_P", RecvDiscCmdRECV_S);
    IrlapRegisterAction("FTimerExpiredXWAIT_P", FTimerExpiredXWAIT_P);
    IrlapRegisterAction("PrimaryRequestXMIT_S", PrimaryRequestXMIT_S);
    IrlapRegisterAction("RecvXchgCmdRXWAIT_S", RecvXchgCmdRXWAIT_S);
    IrlapRegisterAction("RecvDxchgRXWAIT_S", RecvDxchgRXWAIT_S);
    IrlapRegisterAction("RecvDiscCmdRXWAIT_S", RecvDiscCmdRXWAIT_S);
    IrlapRegisterAction("RecvXchgCmdXWAIT_S", RecvXchgCmdXWAIT_S);
    IrlapRegisterAction("RecvDiscCmdXWAIT_S", RecvDiscCmdRXWAIT_S);
    IrlapRegisterAction("RecvRdCmdXWAIT_S", RecvRdRspRECV_P);
    IrlapRegisterAction("FTimerExpiredXWAIT_S", FTimerExpiredXWAIT_S);
    IrlapDefaultHandlerTable[IMS_XWAIT_P] = DefaultHandlerXWAIT_P;
    IrlapDefaultHandlerTable[IMS_RXWAIT_S] = DefaultHandlerRXWAIT_S;
    IrlapDefaultHandlerTable[IMS_XWAIT_S] = DefaultHandlerXWAIT_S;
}
