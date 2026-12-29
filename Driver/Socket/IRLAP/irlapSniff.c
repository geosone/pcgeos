/*
 * irlapSniff.c -- the sniff procedures of the IRLAP driver (irlapSniff.asm:
 * SniffRequest, the states POUT, SNIFF, SLEEP, SCONN and SSETUP;
 * Port32/ABI.md 13ig).  The asm starts its sense, sniff and sleep timers
 * with the event ITEV_P, which the event tables of these states do not
 * take, so the timer actions are never reached there either (see TestTables);
 * they are ported as they are.  The receiver is not switched (the env has no
 * such hook: the serial side comes later).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

#define IRLAP_SENSE_SNIFF_TIMEOUT_TICKS	20

static void
StartSenseTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_P, IRLAP_SENSE_SNIFF_TIMEOUT_TICKS);
}

static void
StartSleepTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_pTimer, ITEV_P, st->IS_sleepTime);
}

static void
SniffRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    StartSenseTimer(st);
    IrlapChangeState(st, IMS_POUT);
}

/* the discovery frame of our own, as a sniff response */
static void
SendSniffXidRspFrame(IrlapStation *st)
{
    IrlapSendUFrame(st, IRLAP_BROADCAST_CONNECTION_ADDR,
		    (byte) (IUR_XID_RSP | 0x10),
		    (const byte *) &st->IS_discoveryXIDFrame,
		    sizeof(IrlapDiscoveryXidFrame));
}

static void
SenseTimerExpiredPOUT(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    if (!IrlapCheckMediaBusy(st)) {
	SendSniffXidRspFrame(st);
	StartSenseTimer(st);			/* the sniff timer */
	IrlapChangeState(st, IMS_SNIFF);
	return;
    }
    StartSleepTimer(st);
    IrlapChangeState(st, IMS_SLEEP);
}

static void
SniffTimerExpiredSNIFF(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    StartSleepTimer(st);
    IrlapChangeState(st, IMS_SLEEP);
}

static void
SleepTimerExpiredSLEEP(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    StartSenseTimer(st);
    IrlapChangeState(st, IMS_POUT);
}

/* RecvDiscoveryXidCmdPOUT / SNIFF: as in NDM (the state becomes REPLY) */
static void
RecvDiscoveryXidCmdSniff(IrlapStation *st, IrlapEvent *ev)
{
    RecvDiscoveryXidCmdNDM(st, ev);
}

/* RecvSnrmCmdSNIFF: a primary found us while we sniffed */
static void
RecvSnrmCmdSNIFF(IrlapStation *st, IrlapEvent *ev)
{
    if (ev->data && ev->dataSize >= 9) {
	/* the asm has the address from the frame already; here it comes
	 * from the frame */
	st->IS_connAddr = (byte) (ev->data[8] & ~IAF_CRBIT);
    }
    IrlapInitConnectionState(st);
    if (ev->data) {
	IrlapNegotiateFromFrame(st, ev->data, ev->dataSize);
    }
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_UA_RSP | 0x10), NULL, 0);
    IrlapApplyConnectionParameters(st);
    IrlapConnectConfirm(st);
    IrlapStartWDTimer(st);
    IrlapChangeState(st, IMS_RECV_S);
}

/* RecvSniffXidRspNDM: somebody sniffs: tell the client */
static void
RecvSniffXidRspNDM(IrlapStation *st, IrlapEvent *ev)
{
    IrlapDiscoveryXidFrame f;

    memset(&f, 0, sizeof(f));
    if (ev->data) {
	memcpy(&f, ev->data,
	       ev->dataSize < sizeof(f) ? ev->dataSize : sizeof(f));
    }
    IrlapDiscoveryIndication(st, DLF_VALID | DLF_SNIFF, &f);
}

static void
SniffConnectRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapChangeState(st, IMS_SCONN);
}

/* RecvSniffXidRspSCONN: the sniffer is there: the SNRM, we are primary */
static void
RecvSniffXidRspSCONN(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    st->IS_connAddr = (byte) ((IrlapGenConnAddr() << 1) | IAF_CRBIT);
    IrlapSendSnrmPacket(st, 0);
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_SSETUP);
}

static void
PTimerExpiredSSETUP(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapDisconnectIndication(st, IC_SNIFF_CONNECTION_FAILURE);
    IrlapChangeState(st, IMS_NDM);
}

static void
RecvUaRspSSETUP(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopTimer(st, &st->IS_pTimer);
    IrlapInitConnectionState(st);
    if (ev->data) {
	IrlapNegotiateFromFrame(st, ev->data, ev->dataSize);
    }
    IrlapApplyConnectionParameters(st);
    IrlapConnectConfirm(st);
    IrlapSendSFrame(st, (byte) (ISC_RR_CMD | 0x10));
    IrlapStartPTimer(st);
    IrlapChangeState(st, IMS_RECV_P);
}

static void
RecvDmRspSSETUP(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapDisconnectIndication(st, IC_SNIFF_CONNECTION_FAILURE);
    IrlapChangeState(st, IMS_NDM);
}

void
IrlapRegisterSniff(void)
{
    IrlapRegisterAction("SniffRequestNDM", SniffRequestNDM);
    IrlapRegisterAction("RecvSniffXidRspNDM", RecvSniffXidRspNDM);
    IrlapRegisterAction("SniffConnectRequestNDM", SniffConnectRequestNDM);
    IrlapRegisterAction("SenseTimerExpiredPOUT", SenseTimerExpiredPOUT);
    IrlapRegisterAction("RecvDiscoveryXidCmdPOUT", RecvDiscoveryXidCmdSniff);
    IrlapRegisterAction("SniffTimerExpiredSNIFF", SniffTimerExpiredSNIFF);
    IrlapRegisterAction("RecvDiscoveryXidCmdSNIFF", RecvDiscoveryXidCmdSniff);
    IrlapRegisterAction("RecvSnrmCmdSNIFF", RecvSnrmCmdSNIFF);
    IrlapRegisterAction("SleepTimerExpiredSLEEP", SleepTimerExpiredSLEEP);
    IrlapRegisterAction("RecvSniffXidRspSCONN", RecvSniffXidRspSCONN);
    IrlapRegisterAction("PTimerExpiredSSETUP", PTimerExpiredSSETUP);
    IrlapRegisterAction("RecvUaRspSSETUP", RecvUaRspSSETUP);
    IrlapRegisterAction("RecvDmRspSSETUP", RecvDmRspSSETUP);
}
