/*
 * ircommCallback.c -- the TinyTP callback of the IrCOMM driver
 * (ircommCallback.asm): connect indication and confirmation, data (the
 * control parameters of IrCOMM are in front of the data of a packet), the
 * disconnect and the status.  Port32/ABI.md 13ii.
 */
#include "../ircommInt.h"

/* SerialBaud (the divisor of 115200) <-> bits per second */
static const struct {
    dword bps;
    word baud;
} baudTable[] = {
    { 115200UL / 1,	SB_115200 },
    { 115200UL / 2,	SB_57600 },
    { 115200UL / 3,	SB_38400 },
    { 115200UL / 6,	SB_19200 },
    { 115200UL / 8,	SB_14400 },
    { 115200UL / 12,	SB_9600 },
    { 115200UL / 16,	SB_7200 },
    { 115200UL / 24,	SB_4800 },
    { 115200UL / 32,	SB_3600 },
    { 115200UL / 48,	SB_2400 },
    { 2000,		SB_2000 },
    { 115200UL / 64,	SB_1800 },
    { 115200UL / 96,	SB_1200 },
    { 115200UL / 192,	SB_600 },
    { 115200UL / 384,	SB_300 }
};

#define NUM_BAUDS	(sizeof(baudTable) / sizeof(baudTable[0]))

/*
 * IrCommGetBaudRate: the SerialBaud of a data rate in bits per second:
 * the fastest one that is not faster.  (The asm compares the rate with
 * hex numbers that are neither the rates nor decimal digits: 19200 as
 * 0x19200, 2400 as 0x960, and the high word as a divisor.)
 */
word IrCommGetBaudRate(dword rate)
{
    word i;

    /* the table goes from the fastest to the slowest, but SB_2000 is
     * between 2400 and 1800 */
    for (i = 0; i < NUM_BAUDS; i++)
	if (rate >= baudTable[i].bps)
	    return baudTable[i].baud;
    return SB_300;
}

/* the data rate of a SerialBaud */
dword IrCommGetDataRate(word baud)
{
    word i;

    for (i = 0; i < NUM_BAUDS; i++)
	if (baudTable[i].baud == baud)
	    return baudTable[i].bps;
    return baud ? 115200UL / baud : 115200UL;
}

/* ------------------------------------------------ control parameters */

static void ControlServiceType(IrSerialPortData *p, const byte *v, word len)
{
    (void) len;
    p->ISPD_serviceType = v[0];
}

static void ControlDataRate(IrSerialPortData *p, const byte *v, word len)
{
    dword rate = ((dword) v[0] << 24) | ((dword) v[1] << 16) |
		 ((dword) v[2] << 8) | v[3];

    (void) len;
    p->ISPD_curState.SPS_baud = IrCommGetBaudRate(rate);
}

/*
 * ControlDataFormat: the data format of IrCOMM is the SerialFormat: the
 * parity enable bit, the parity (odd, even, mark, space), the stop bit
 * and the length of a character are in the same bits.  (The asm decodes
 * it bit by bit: the parities mark and even swapped, a 7 bit character
 * as 8 bits (6 OR 7), the stop bit inverted, and the old length never
 * cleared.)
 */
static void ControlDataFormat(IrSerialPortData *p, const byte *v, word len)
{
    byte df = v[0], f = 0;

    (void) len;
    if (df & ICDF_PARITY_EN)
	f |= df & (ICDF_PARITY_EN | ICDF_PARITY);
    f |= df & ICDF_STOP_BITS;
    f |= df & ICDF_CHAR_LEN;
    p->ISPD_curState.SPS_format = (byte) ((p->ISPD_curState.SPS_format &
					   (SF_DLAB | SF_BREAK)) | f);
}

static void ControlFlowControl(IrSerialPortData *p, const byte *v, word len)
{
    byte al = v[0], f = 0;

    (void) len;
    if (al & (ICFC_XON_XOFF_INPUT | ICFC_XON_XOFF_OUTPUT))
	f = IF_SOFTWARE;
    if (al & (byte) ~(ICFC_XON_XOFF_INPUT | ICFC_XON_XOFF_OUTPUT)) {
	f |= IF_HARDWARE;
	if (al & (ICFC_RTS_CTS_INPUT | ICFC_RTS_CTS_OUTPUT)) {
	    p->ISPD_stopCtrl = SMC_RTS;
	    p->ISPD_stopSignal = SMS_CTS;
	} else if (al & (ICFC_DSR_DTR_INPUT | ICFC_DSR_DTR_OUTPUT)) {
	    /* (the asm copies the RTS/CTS lines here) */
	    p->ISPD_stopCtrl = SMC_DTR;
	    p->ISPD_stopSignal = SMS_DSR;
	}
	/* ENQ/ACK: the serial driver has none */
    }
    if (f) {
	if (al & (ICFC_XON_XOFF_INPUT | ICFC_RTS_CTS_INPUT |
		  ICFC_DSR_DTR_INPUT | ICFC_ENQ_ACK_INPUT))
	    f |= IF_INPUT;
	if (al & (ICFC_XON_XOFF_OUTPUT | ICFC_RTS_CTS_OUTPUT |
		  ICFC_DSR_DTR_OUTPUT | ICFC_ENQ_ACK_OUTPUT))
	    f |= IF_OUTPUT;
    }
    p->ISPD_flow = f;
}

static void ControlNone(IrSerialPortData *p, const byte *v, word len)
{
    (void) p;
    (void) v;
    (void) len;
}

static void ControlBreak(IrSerialPortData *p, const byte *v, word len)
{
    DriverRegs r;

    (void) len;
    if (!(v[0] & ICB_SET) || !p->ISPD_inStream)
	return;
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_WRITE;			/* posted by the writer (the asm: READ) */
    r.DR_bx = p->ISPD_inStream;
    r.DR_cx = SERIAL_ERROR_BREAK;
    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
}

static void NotifyModem(IrSerialPortData *p, byte status)
{
    p->ISPD_modemStatus = status;
    if (p->ISPD_inStream)
	StreamNotify(StreamDataOf(p->ISPD_inStream), &p->ISPD_modemEvent,
		     STREAM_NOACK, status, 0);
}

/* the peer is a DTE: its RTS and DTR are our SMS_RTS and SMS_DTR */
static void ControlDTE(IrSerialPortData *p, const byte *v, word len)
{
    byte al = v[0], cl = 0;

    (void) len;
    p->ISPD_peerRole = SR_DTE;
    if (p->ISPD_modemEvent.SN_type == SNM_NONE)
	return;
    if (al & ICDTE_RTS_DELTA) {
	cl |= SMS_RTS_CHANGED;
	if (al & ICDTE_RTS_STATE)
	    cl |= SMS_RTS;
    }
    if (al & ICDTE_DTR_DELTA) {
	cl |= SMS_DTR_CHANGED;
	if (al & ICDTE_DTR_STATE)
	    cl |= SMS_DTR;
    }
    NotifyModem(p, cl);
}

/* the peer is a DCE: the setting is a SerialModemStatus as it is */
static void ControlDCE(IrSerialPortData *p, const byte *v, word len)
{
    (void) len;
    p->ISPD_peerRole = SR_DCE;
    if (p->ISPD_modemEvent.SN_type == SNM_NONE)
	return;
    NotifyModem(p, v[0]);
}

/* the peer wants our line settings */
static void ControlPoll(IrSerialPortData *p, const byte *v, word len)
{
    byte buf[4];

    (void) v;
    (void) len;
    buf[0] = 3;				/* control length */
    if (p->ISPD_clientRole == SR_DCE) {
	buf[1] = ICCP_DCE;
	buf[3] = p->ISPD_dceSetting;
    } else {
	buf[1] = ICCP_DTE;
	buf[3] = p->ISPD_dteSetting;
    }
    buf[2] = 1;				/* PL */
    PortEmulatorWriteControlData(p, buf);
}

typedef struct {
    byte pi;
    byte len;			/* the length IrCOMM says it has */
    void (*routine)(IrSerialPortData *p, const byte *v, word len);
} ParamRoutineEntry;

static const ParamRoutineEntry controlParamTable[] = {
    { ICCP_SERVICE_TYPE,	1, ControlServiceType },
    { ICCP_DATA_RATE,		4, ControlDataRate },
    { ICCP_DATA_FORMAT,		1, ControlDataFormat },
    { ICCP_FLOW_CONTROL,	1, ControlFlowControl },
    { ICCP_XON_XOFF,		2, ControlNone },
    { ICCP_ENQ_ACK,		2, ControlNone },
    { ICCP_LINE_STATUS,		1, ControlNone },
    { ICCP_BREAK,		1, ControlBreak },
    { ICCP_DTE,			1, ControlDTE },
    { ICCP_DCE,			1, ControlDCE },
    { ICCP_POLL,		0, ControlPoll }
};

/*
 * IrCommProcessControlParams: the control parameters of a packet: size
 * is the number of bytes behind the control length byte, clen the
 * control length; *data is advanced over the parameters.  Returns the
 * number of bytes of user data.  A parameter is passed to its routine
 * only if it has the length IrCOMM gives it (the asm checks that in EC
 * only, and the routines would read beyond the parameter); unknown
 * ones are skipped.
 */
static word ProcessControlParams(IrSerialPortData *p, const byte **data,
				 word size, byte clen)
{
    const byte *s = *data;
    word user, left = clen, i;

    if (!clen)
	return size;
    if (clen > size)
	clen = (byte) size;
    left = clen;
    user = size - clen;
    while (left >= 2) {
	byte pi = s[0], pl = s[1];

	if ((word) pl + 2 > left)
	    break;			/* (the asm: invalid control length) */
	for (i = 0; i < sizeof(controlParamTable) /
		 sizeof(controlParamTable[0]); i++)
	    if (controlParamTable[i].pi == pi) {
		if (controlParamTable[i].len == pl)
		    controlParamTable[i].routine(p, s + 2, pl);
		break;
	    }
	s += pl + 2;
	left -= pl + 2;
    }
    *data += clen;
    return user;
}

/*
 * ControlAccountForCredit: the control bytes of a packet are no data
 * the application will read: they count for the credit at once
 */
static void ControlAccountForCredit(IrSerialPortData *p, byte clen)
{
    (void) ThreadPSem(creditSem);
    p->ISPD_bytesDealtWith += (word) clen + CONTROL_LENGTH_SIZE;
    if (p->ISPD_packetDataSizeIn &&
	p->ISPD_packetDataSizeIn <= p->ISPD_bytesDealtWith) {
	p->ISPD_bytesDealtWith -= p->ISPD_packetDataSizeIn;
	IrCommAdvanceTTPCredit(p, 1);
    }
    ThreadVSem(creditSem);
}

/*
 * CheckInitialControlParameters: the data of a connect indication or
 * confirmation are control parameters (a control length byte and the
 * parameters); they are freed
 */
static void CheckInitialControlParameters(IrSerialPortData *p,
					  const IrlmpConnectArgs *a)
{
    const byte *s;
    byte clen;

    if (!a->ICA_dataSize)
	return;
    HugeLMemLock(OptrToHandle(a->ICA_data));
    s = (const byte *) LMemDeref(a->ICA_data) + a->ICA_dataOffset;
    clen = *s++;
    (void) ProcessControlParams(p, &s, (word) (a->ICA_dataSize - 1), clen);
    HugeLMemUnlock(OptrToHandle(a->ICA_data));
    (void) HugeLMemFree(a->ICA_data);
}

/* -------------------------------------------------------- the callback */

static void SetPacketSizes(IrSerialPortData *p, const IrlmpConnectArgs *a)
{
    /* the size we send and the size we receive: the two data sizes the
     * connection negotiated (ICP_dataSize and ICP_dataSizeIn) */
    p->ISPD_packetDataSize =
	IrlmpGetPacketSize(a->ICA_QoS.QOS_param.ICP_dataSize);
    p->ISPD_packetDataSizeIn =
	IrlmpGetPacketSize(a->ICA_QoS.QOS_param.ICP_dataSizeIn);
}

static void ConnectIndication(IrSerialPortData *p, IrlmpConnectArgs *a)
{
    word credits;
    IrlmpConnectArgs ca;

    SetPacketSizes(p, a);
    CheckInitialControlParameters(p, a);
    p->ISPD_state = ICFS_WAITR;
    if (PortEmulatorStreamSetup(p, &credits)) {
	(void) IrCommDisconnectRequest(p);
	return;
    }
    memset(&ca, 0, sizeof(ca));
    ca.ICA_dataSize = 0;
    (void) TTPConnectResponse(p->ISPD_client, (IrlmpDataArgs *) &ca);
    p->ISPD_state = ICFS_CONN;
    p->ISPD_irlapStatus = ISIT_OK;
    IrCommAdvanceTTPCredit(p, credits);
    PortEmulatorSendInitialLineSettings(p);
}

static void ConnectConfirmation(IrSerialPortData *p, IrlmpConnectArgs *a)
{
    SetPacketSizes(p, a);
    CheckInitialControlParameters(p, a);
    p->ISPD_state = ICFS_CONN;
    p->ISPD_irlapStatus = ISIT_OK;
    ThreadVSem(connectionSem);
}

/*
 * DataIndication: a packet.  The part of the packet that is not data
 * (the room the peer did not use, the control bytes) is credit at once,
 * what the application reads (HandleCreditCounterRead) later.
 */
static void DataIndication(IrSerialPortData *p, IrlmpDataArgs *a)
{
    word size = a->IDA_dataSize, user;
    const byte *s;
    byte clen;

    if (!size)
	return;
    HugeLMemLock(OptrToHandle(a->IDA_data));
    s = (const byte *) LMemDeref(a->IDA_data) + a->IDA_dataOffset;
    (void) ThreadPSem(creditSem);
    if (p->ISPD_packetDataSizeIn > size)
	p->ISPD_bytesDealtWith += p->ISPD_packetDataSizeIn - size;
    if (p->ISPD_packetDataSizeIn &&
	p->ISPD_packetDataSizeIn <= p->ISPD_bytesDealtWith) {
	p->ISPD_bytesDealtWith -= p->ISPD_packetDataSizeIn;
	IrCommAdvanceTTPCredit(p, 1);
    }
    ThreadVSem(creditSem);
    clen = *s++;
    size--;
    ControlAccountForCredit(p, clen);
    user = ProcessControlParams(p, &s, size, clen);
    if (user && p->ISPD_inStream) {
	DriverRegs r;

	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_NO_BLOCK;
	r.DR_bx = p->ISPD_inStream;
	r.DR_cx = user;
	r.DR_dsSi = (void *) s;
	(void) StreamStrategy(DR_STREAM_WRITE, &r);
    }
    HugeLMemUnlock(OptrToHandle(a->IDA_data));
    (void) HugeLMemFree(a->IDA_data);
}

/*
 * DisconnectIndication: the streams cannot be torn down here (the
 * callback runs in the library's thread): the driver's thread does it.
 * A connect that is refused is the connecting thread's to be told (the
 * asm tells the thread, which tells it only if the state is still
 * WAITI: the state was made IDLE by then, and the thread is not even
 * made yet; the connect never ends).
 */
static void DisconnectIndication(IrSerialPortData *p, IrlmpDataArgs *a)
{
    IrCommFsmState was = p->ISPD_state;

    p->ISPD_irlapStatus = ISIT_DISCONNECTED;
    p->ISPD_state = ICFS_IDLE;
    if (was == ICFS_WAITI)
	ThreadVSem(connectionSem);
    else
	IrCommThreadDisconnect();
    if (a->IDA_dataSize)
	(void) HugeLMemFree(a->IDA_data);
}

void _pascal IrCommTTPCallback(ClientHandle client,
			       IrlmpIndicationOrConfirmation type,
			       word extra, IrlmpCallbackData data,
			       word status)
{
    IrSerialPortData *p = &irPort;

    (void) client;
    (void) extra;
    switch ((int) type) {
    case TTPIC_CONNECT_INDICATION:
	ConnectIndication(p, (IrlmpConnectArgs *) data);
	break;
    case TTPIC_CONNECT_CONFIRMATION:
	ConnectConfirmation(p, (IrlmpConnectArgs *) data);
	break;
    case TTPIC_DISCONNECT_INDICATION:
	DisconnectIndication(p, (IrlmpDataArgs *) data);
	break;
    case TTPIC_DATA_INDICATION:
	DataIndication(p, (IrlmpDataArgs *) data);
	break;
    case IIC_STATUS_INDICATION:
	p->ISPD_irlapStatus = status;
	break;
    case TTPIC_STATUS_CONFIRMATION:
	connStatus = status;
	ThreadVSem(statusSem);
	break;
    default:
	break;
    }
}
