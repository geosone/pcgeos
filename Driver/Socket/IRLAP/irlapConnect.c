/*
 * irlapConnect.c -- the connection set-up of the IRLAP driver
 * (irlapConnect.asm: ConnectRequestNDM, DisconnectRequestNDM,
 * RecvSnrmCmdNDM, DefaultHandlerNDM, ConnectResponseCONN,
 * DisconnectRequestCONN, FTimerExpiredSETUP, RecvSnrmCmdSETUP,
 * RecvUaRspSETUP, RecvDmRspSETUP, StartCWDTimer, StopCWDTimer;
 * irlapActions.asm: SendSnrmPacket, SendUaRspFrame, SendSnrmUaRspFrame,
 * SendFrmrFrame, PrepareFrmrFrame, SendRdRspFrame, ConnectIndication,
 * ConnectConfirm, PrepareNegotiationParams; Port32/ABI.md 13ig).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "irlapInt.h"

#define IS_wdTimer	IS_pTimer

static void
Put32(byte *p, dword v)
{
    memcpy(p, &v, 4);
}

static dword
Get32(const byte *p)
{
    dword v;

    memcpy(&v, p, 4);
    return v;
}

/* SendSnrmPacket: the SNRM command with our parameters; a socket client
 * adds the connection flags and its 16 bytes of address */
void
IrlapSendSnrmPacket(IrlapStation *st, word flags)
{
    byte buf[30 + 2 + IRLAP_ADDRESS_LEN];
    word size = 30;

    Put32(buf, st->IS_devAddr);
    Put32(buf + 4, st->IS_destDevAddr);
    buf[8] = st->IS_connAddr;
    IrlapGetConnectionParams(st, buf + 9);
    if (st->IS_status & ISS_SOCKET_CLIENT) {
	buf[30] = (byte) flags;
	buf[31] = (byte) (flags >> 8);
	memcpy(buf + 32, st->IS_discoveryXIDFrame.IDXF_discoveryInfo,
	       IRLAP_ADDRESS_LEN);
	size = sizeof(buf);
    }
    IrlapSendUFrame(st, (byte) (IRLAP_BROADCAST_CONNECTION_ADDR | IAF_CRBIT),
		    (byte) (IUC_SNRM_CMD | 0x10), buf, size);
}

/* SendSnrmUaRspFrame: the UA response with our (negotiated) parameters */
static void
SendSnrmUaRspFrame(IrlapStation *st)
{
    byte buf[8 + 21];

    Put32(buf, st->IS_devAddr);
    Put32(buf + 4, st->IS_destDevAddr);
    IrlapGetConnectionParams(st, buf + 8);
    IrlapSendUFrame(st, st->IS_connAddr, (byte) (IUR_UA_RSP | 0x10), buf,
		    sizeof(buf));
}

/* PrepareNegotiationParams: the parameters of the client's QualityOfService
 * (or the .ini file's if it asks for the defaults); returns the device */
static dword
PrepareNegotiationParams(IrlapStation *st, const IrlapEvent *ev)
{
    IrlapQos qos;

    if (!ev->data || ev->dataSize < sizeof(qos)) {
	IrlapInitializeNegotiationParams(st);
	return IRLAP_NULL_DEV_ADDR;
    }
    memcpy(&qos, ev->data, sizeof(qos));
    if (qos.QOS_flags & QOSF_DEFAULT_PARAMS) {
	IrlapInitializeNegotiationParams(st);
    } else {
	st->IS_connectionParams = qos.QOS_param;
    }
    return qos.QOS_devAddr;
}

/* the connection indication: a status indication, then the client */
static void
ConnectIndication(IrlapStation *st)
{
    IrlapIndication ind;
    const byte *snrm = st->IS_remoteSnrmFrame;

    IrlapStatusIndication(st, ISIT_CONNECTED);
    memset(&ind, 0, sizeof(ind));
    ind.type = NII_CONNECT_INDICATION;
    ind.devAddr = st->IS_destDevAddr;
    ind.params = &st->IS_connectionParams;
    if ((st->IS_status & ISS_SOCKET_CLIENT) && snrm &&
	st->IS_remoteSnrmSize >= 30 + 2 + IRLAP_ADDRESS_LEN) {
	ind.connFlags = (word) (snrm[30] | (snrm[31] << 8));
	ind.userAddr = snrm + 32;
    }
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

void
IrlapConnectConfirm(IrlapStation *st)
{
    IrlapIndication ind;

    IrlapStatusIndication(st, ISIT_CONNECTED);
    memset(&ind, 0, sizeof(ind));
    ind.type = NII_CONNECT_CONFIRMATION;
    ind.devAddr = st->IS_devAddr;
    ind.params = &st->IS_connectionParams;
    st->IS_env.indicate(st->IS_env.ctx, &ind);
}

/* StartCWDTimer: twice the maximum turnaround time */
static void
StartCWDTimer(IrlapStation *st)
{
    IrlapStartTimer(st, &st->IS_wdTimer, ITEV_WD,
		    (word) (st->IS_maxTurnAround << 1));
}

void
IrlapStopCWDTimer(IrlapStation *st)
{
    st->IS_retryCount = 0;
    IrlapStopTimer(st, &st->IS_wdTimer);
}

/* ---- NDM ---- */

/* ConnectRequestNDM: the client's request: ev->data the QualityOfService,
 * ev->cx the connection flags */
static void
ConnectRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    dword dest = PrepareNegotiationParams(st, ev);

    if (ev->cx & ICF_SNIFF) {
	SniffConnectRequestNDM(st, ev);	/* state SCONN; the asm returns */
	return;
    }
    if (IrlapCheckMediaBusy(st)) {
	IrlapDisconnectIndication(st, IC_MEDIA_BUSY);
	return;
    }
    st->IS_connAddr = (byte) ((IrlapGenConnAddr() << 1) | IAF_CRBIT);
    st->IS_destDevAddr = dest;
    st->IS_connFlags = ev->cx;
    IrlapSendSnrmPacket(st, ev->cx);
    /* a default maximum turnaround time so that the F timer does not run
     * out too soon */
    st->IS_maxTurnAround = IRLAP_DEFAULT_F_TIMER_VALUE;
    IrlapStartFTimer(st);
    st->IS_retryCount = 0;
    IrlapChangeState(st, IMS_SETUP);
}

/* DisconnectRequestNDM: the socket link is closed, a notification */
static void
DisconnectRequestNDM(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    st->IS_status &= ~(ISS_SOCKET_LINK_OPEN | ISS_PENDING_DISCONNECT);
    IrlapStatusIndication(st, ISIT_DISCONNECTED);
}

/* RecvSnrmCmdNDM: a remote wants to connect to us; the frame is kept
 * whatever happens (the earlier one is freed with the event) */
static void
RecvSnrmCmdNDM(IrlapStation *st, IrlapEvent *ev)
{
    const byte *f = ev->data;
    byte ca;
    dword src;

    if (f && ev->dataSize >= 9 && Get32(f + 4) == st->IS_devAddr) {
	src = Get32(f);
	ca = (byte) (f[8] & ~IAF_CRBIT);
	if (src != IRLAP_NULL_DEV_ADDR && src != IRLAP_BROADCAST_DEV_ADDR &&
	    ca != IRLAP_BROADCAST_CONNECTION_ADDR &&
	    ca != IRLAP_NULL_CONNECTION_ADDR) {
	    st->IS_destDevAddr = src;
	    st->IS_connAddr = ca;
	    /* negotiate before the client hears of it; the result of the
	     * negotiation is not looked at, as in the asm */
	    IrlapInitializeNegotiationParams(st);
	    IrlapNegotiateFromFrame(st, f, ev->dataSize);
	    {
		/* ConnectIndication reads the stored frame */
		byte *old = st->IS_remoteSnrmFrame;
		word oldSize = st->IS_remoteSnrmSize;

		st->IS_remoteSnrmFrame = ev->data;
		st->IS_remoteSnrmSize = ev->dataSize;
		ConnectIndication(st);
		st->IS_remoteSnrmFrame = old;
		st->IS_remoteSnrmSize = oldSize;
	    }
	    IrlapChangeState(st, IMS_CONN);
	}
    }
    /* save the frame; the old one goes with the event */
    {
	byte *old = st->IS_remoteSnrmFrame;
	word oldSize = st->IS_remoteSnrmSize;

	st->IS_remoteSnrmFrame = ev->data;
	st->IS_remoteSnrmSize = ev->dataSize;
	ev->data = old;
	ev->dataSize = oldSize;
    }
}

/* DefaultHandlerNDM: since the errata nothing is answered in NDM */
static Boolean
DefaultHandlerNDM(IrlapStation *st, IrlapEvent *ev)
{
    (void) st;
    (void) ev;
    return FALSE;
}

/* ---- CONN ---- */

/* ConnectResponseCONN: the client accepts (ev->data the QualityOfService):
 * the UA response, the line, the secondary's states */
static void
ConnectResponseCONN(IrlapStation *st, IrlapEvent *ev)
{
    IrlapQos qos;
    Boolean useDefault = FALSE;

    IrlapInitConnectionState(st);
    if (ev->data && ev->dataSize >= sizeof(qos)) {
	memcpy(&qos, ev->data, sizeof(qos));
	useDefault = (qos.QOS_flags & QOSF_DEFAULT_PARAMS) != 0;
    }
    if (!useDefault) {
	/* the client's own parameters: it may only limit what was
	 * negotiated, so no new negotiation; the SNRM frame is not needed */
	PrepareNegotiationParams(st, ev);
	if (st->IS_remoteSnrmFrame) {
	    free(st->IS_remoteSnrmFrame);
	    st->IS_remoteSnrmFrame = NULL;
	    st->IS_remoteSnrmSize = 0;
	}
    }
    SendSnrmUaRspFrame(st);
    IrlapApplyConnectionParameters(st);
    StartCWDTimer(st);
    st->IS_status &= ~ISS_CONNECTION_CONFIRMED;
    IrlapChangeState(st, IMS_RECV_S);
}

/* DisconnectRequestCONN: refuse with DM */
static void
DisconnectRequestCONN(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapSendUFrame(st, IRLAP_BROADCAST_CONNECTION_ADDR, IUR_DM_RSP, NULL, 0);
    st->IS_status &= ~ISS_PENDING_DISCONNECT;
    IrlapChangeState(st, IMS_NDM);
}

/* ---- SETUP ---- */

/* FTimerExpiredSETUP: the SNRM again after a random backoff, or give up */
static void
FTimerExpiredSETUP(IrlapStation *st, IrlapEvent *ev)
{
    byte backoff;

    (void) ev;
    if ((signed char) st->IS_retryCount >= (signed char) st->IS_retryN3) {
	IrlapDisconnectIndication(st, IC_CONNECTION_FAILURE);
	IrlapChangeState(st, IMS_NDM);
	return;
    }
    backoff = IrlapGenerateRandom8(30);
    if (st->IS_env.sleep) {
	st->IS_env.sleep(st->IS_env.ctx, backoff);
    }
    /* (the asm gives SendSnrmPacket the leftover of the sleep as the flags
     * of a socket client; the flags of the request are what is meant) */
    IrlapSendSnrmPacket(st, st->IS_connFlags);
    IrlapStartFTimer(st);
    st->IS_retryCount++;
}

/* RecvSnrmCmdSETUP: contending SNRMs: the station with the smaller address
 * stays primary; if the remote's is larger we become its secondary */
static void
RecvSnrmCmdSETUP(IrlapStation *st, IrlapEvent *ev)
{
    const byte *f = ev->data;

    if (!f || ev->dataSize < 9) {
	return;
    }
    if (Get32(f) < st->IS_devAddr) {
	return;		/* we are primary and wait for the UA */
    }
    st->IS_destDevAddr = Get32(f);
    st->IS_connAddr = (byte) (f[8] & ~IAF_CRBIT);
    if (st->IS_remoteSnrmFrame) {
	free(st->IS_remoteSnrmFrame);
    }
    st->IS_remoteSnrmFrame = ev->data;
    st->IS_remoteSnrmSize = ev->dataSize;
    ev->data = NULL;
    IrlapStopTimer(st, &st->IS_fTimer);
    SendSnrmUaRspFrame(st);
    IrlapApplyConnectionParameters(st);
    StartCWDTimer(st);
    st->IS_status &= ~ISS_CONNECTION_CONFIRMED;
    IrlapConnectConfirm(st);
    StartCWDTimer(st);
    /* one turnaround before our data: the other side may send first */
    st->IS_status |= ISS_YIELD_DATA_XMIT;
    IrlapChangeState(st, IMS_RECV_S);
}

/* RecvUaRspSETUP: the answer to our SNRM: negotiate, the first RR poll */
static void
RecvUaRspSETUP(IrlapStation *st, IrlapEvent *ev)
{
    IrlapStopTimer(st, &st->IS_fTimer);
    if (!ev->data || IrlapNegotiateFromFrame(st, ev->data, ev->dataSize)) {
	return;
    }
    IrlapInitConnectionState(st);
    IrlapApplyConnectionParameters(st);
    IrlapSendSFrame(st, (byte) (ISC_RR_CMD | 0x10));
    IrlapConnectConfirm(st);
    IrlapStartFTimer(st);
    IrlapChangeState(st, IMS_RECV_P);
}

static void
RecvDmRspSETUP(IrlapStation *st, IrlapEvent *ev)
{
    (void) ev;
    IrlapDisconnectIndication(st, IC_REMOTE_DISCONNECTION);
    IrlapChangeState(st, IMS_NDM);
}

void
IrlapRegisterConnect(void)
{
    IrlapRegisterAction("ConnectRequestNDM", ConnectRequestNDM);
    IrlapRegisterAction("DisconnectRequestNDM", DisconnectRequestNDM);
    IrlapRegisterAction("RecvSnrmCmdNDM", RecvSnrmCmdNDM);
    IrlapRegisterAction("ConnectResponseCONN", ConnectResponseCONN);
    IrlapRegisterAction("DisconnectRequestCONN", DisconnectRequestCONN);
    IrlapRegisterAction("FTimerExpiredSETUP", FTimerExpiredSETUP);
    IrlapRegisterAction("RecvSnrmCmdSETUP", RecvSnrmCmdSETUP);
    IrlapRegisterAction("RecvUaRspSETUP", RecvUaRspSETUP);
    IrlapRegisterAction("RecvDmRspSETUP", RecvDmRspSETUP);
    IrlapDefaultHandlerTable[IMS_NDM] = DefaultHandlerNDM;
}
