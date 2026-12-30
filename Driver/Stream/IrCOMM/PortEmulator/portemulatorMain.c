/*
 * portemulatorMain.c -- the strategy routine of the IrCOMM driver
 * (portemulatorMain.asm): a serial driver with one port, the IrCOMM
 * connection.  Port32/ABI.md 13ii.
 *
 * Where the C code differs from the asm it is marked.  The asm holds
 * streamSemaphore for the whole of every call, a blocking read or write
 * too: another thread cannot close the port then, and the thread that
 * destroys the streams of a lost connection waits for the writer that
 * waits for room in the stream for ever.  Here a read or write does not
 * hold it while it transfers (the stream driver wakes the blocked
 * threads when the stream is destroyed).
 */
#include "../ircommInt.h"

IrSerialPortData irPort;
HugeLMemHandle vmFile;
dword openAddr = NO_ADDR;
byte ircommLSAP = NO_LSAP;
SemaphoreHandle discoverySem, outputSem, creditSem, streamSemaphore;
byte iasIgnore;
word flushTime = OUTPUT_FLUSH_TIME;

/* ------------------------------------------------------------ init */

static void InitPort(IrSerialPortData *p)
{
    memset(p, 0, sizeof(*p));
    p->ISPD_mode = SM_COOKED;
    p->ISPD_flow = IF_INPUT | IF_OUTPUT | IF_SOFTWARE;
    p->ISPD_stopCtrl = SMC_RTS;
    p->ISPD_stopSignal = SMS_CTS;
    p->ISPD_clientRole = SR_DTE;
    p->ISPD_peerRole = SR_DTE;
    p->ISPD_state = ICFS_IDLE;
    p->ISPD_dteSetting = 0x0f;
    p->ISPD_dceSetting = 0xff;
}

static void IrCommInit(void)
{
    InitPort(&irPort);
    discoverySem = ThreadAllocSem(0);
    outputSem = ThreadAllocSem(1);
    creditSem = ThreadAllocSem(1);
    streamSemaphore = ThreadAllocSem(1);
    IrCommMainInit();
    /* the packets: 32 blocks, chunks of 1024 to 4096 */
    vmFile = HugeLMemCreate(32, 1024, 4096);
}

static void IrCommExit(void)
{
    if (vmFile) {
	(void) HugeLMemDestroy(vmFile);
	vmFile = 0;
    }
    IrCommUtilsExit();
    IrCommMainExit();
    ThreadFreeSem(discoverySem);
    ThreadFreeSem(outputSem);
    ThreadFreeSem(creditSem);
    ThreadFreeSem(streamSemaphore);
}

/* ------------------------------------------------------------ helpers */

static Boolean CheckConnection(IrSerialPortData *p)
{
    return p->ISPD_state != ICFS_CONN;		/* TRUE: no connection */
}

/* a call passed to the stream driver with the stream's token */
static Boolean ThroughStream(word function, StreamToken s, DriverRegs *r,
			     dword unit)
{
    DriverRegs w = *r;
    Boolean carry;

    w.DR_bx = s;
    carry = StreamStrategy(function, &w);
    *r = w;
    r->DR_bx = unit;
    return carry;
}

/* IrCommCallStreamDriver: the input stream for the reading side, else
 * the output stream */
static Boolean CallStreamDriver(word function, IrSerialPortData *p,
				DriverRegs *r)
{
    StreamToken s = (sword) r->DR_ax == STREAM_READ ? p->ISPD_inStream :
						       p->ISPD_outStream;

    if (!s)
	return TRUE;
    return ThroughStream(function, s, r, r->DR_bx);
}

/* ------------------------------------------------------------- open */

static Boolean IrCommOpen(DriverRegs *r)
{
    IrSerialPortData *p = UtilsGetPortData((word) r->DR_bx);
    word inSize = (word) r->DR_cx, outSize = (word) r->DR_dx;
    IrlmpLsapSel sel = IRLMP_ANY_LSAP_SEL;
    ClientHandle client;

    if (p->ISPD_client) {			/* (the asm: an output stream) */
	r->DR_ax = STREAM_DEVICE_IN_USE;
	return TRUE;
    }
    /* a new port: the settings of the last one are gone (the asm keeps
     * them: a DTR only setting is sent again) */
    InitPort(p);
    (void) UtilsGetPortData((word) r->DR_bx);
    p->ISPD_procHandle = GeodeGetProcessHandle();
    p->ISPD_inStreamSize = inSize;
    p->ISPD_outStreamSize = outSize;
    p->ISPD_state = ICFS_IDLE;
    if (p->ISPD_passive & SPS_PASSIVE) {
	/* IrCommPassiveOpen: wait for a connection; the service is in the
	 * IAS */
	p->ISPD_passive &= (byte) ~(SPS_BUFFER_FULL | SPS_PREEMPTED);
	if (TTPRegister(&sel, 0, (void *) IrCommTTPCallback, &client)) {
	    r->DR_ax = STREAM_NO_DEVICE;
	    return TRUE;
	}
	p->ISPD_client = client;
	if (IrAddToIas(p, sel)) {
	    p->ISPD_client = 0;
	    (void) TTPUnregister(client);
	    r->DR_ax = STREAM_NO_DEVICE;
	    return TRUE;
	}
	return FALSE;
    }
    if (TTPRegister(&sel, 0, (void *) IrCommTTPCallback, &client)) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    p->ISPD_client = client;
    if (PortEmulatorEstablishConnection(p)) {
	/* (a refused connect has unregistered it already) */
	if (p->ISPD_client) {
	    p->ISPD_client = 0;
	    (void) TTPUnregister(client);
	}
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    return FALSE;
}

static void IrCommClose(IrSerialPortData *p, sword how)
{
    IrCommFsmState state = p->ISPD_state;

    if (state == ICFS_CONN) {
	ThreadVSem(streamSemaphore);
	PortEmulatorDestroyStreams(p, how);
	(void) ThreadPSem(streamSemaphore);
    }
    if (state != ICFS_IDLE)
	PortEmulatorDisconnect(p);
    PortEmulatorCleanup(p);
    PortEmulatorClearNotifiers(p);
}

/* ------------------------------------------------------- notifiers */

/* PortEmulatorSetEventLocal: the notifier is ours, to be given to the
 * streams when they are there */
static void SetEventLocal(IrSerialPortData *p, word event, DriverRegs *r)
{
    StreamNotifier *n;

    switch (event) {
    case SNE_MODEM:
	n = &p->ISPD_modemEvent;
	break;
    case SNE_DATA:
	n = &p->ISPD_dataEvent;
	break;
    case SNE_ERROR:
	n = &p->ISPD_errorEvent;
	break;
    default:
	n = &p->ISPD_passiveEvent;
	break;
    }
    n->SN_type = (byte) (r->DR_ax & SNT_HOW);
    if (n->SN_type == SNM_MESSAGE)
	n->SN_dest.SND_message = ConstructOptr((Handle) r->DR_cx,
					       (ChunkHandle) r->DR_dx);
    else
	n->SN_dest.SND_routine = r->DR_farPtr;
    n->SN_data = (word) r->DR_bp;
}

/* the modem notifier is told the state at once */
static void NotifyModemEventChanged(IrSerialPortData *p)
{
    StreamToken s = p->ISPD_inStream ? p->ISPD_inStream : p->ISPD_outStream;

    if (!s)
	return;
    StreamNotify(StreamDataOf(s), &p->ISPD_modemEvent, STREAM_NOACK,
		 (word) (p->ISPD_modemStatus | SMS_DTR_CHANGED |
			 SMS_RTS_CHANGED | SMS_DSR_CHANGED |
			 SMS_CTS_CHANGED), 0);
}

static Boolean IrCommSetNotify(IrSerialPortData *p, DriverRegs *r)
{
    word event = (word) ((r->DR_ax & SNT_EVENT) >> SNT_EVENT_OFFSET);
    StreamToken s;

    SetEventLocal(p, event, r);
    if (event == SNE_MODEM) {
	NotifyModemEventChanged(p);
	return FALSE;
    }
    if (event == SNE_PASSIVE)
	return FALSE;
    s = (r->DR_ax & SNT_READER) ? p->ISPD_inStream : p->ISPD_outStream;
    if (s)
	(void) ThroughStream(DR_STREAM_SET_NOTIFY, s, r, r->DR_bx);
    return FALSE;
}

/* ------------------------------------------------ reading, writing */

/*
 * HandleCreditCounterRead: bytes were read: when a packet's worth has
 * been, the peer gets the credit for it
 */
void HandleCreditCounterRead(IrSerialPortData *p, word bytes)
{
    word credits = 0;

    (void) ThreadPSem(creditSem);
    p->ISPD_bytesDealtWith += bytes;
    if (p->ISPD_packetDataSizeIn)
	while (p->ISPD_packetDataSizeIn <= p->ISPD_bytesDealtWith) {
	    p->ISPD_bytesDealtWith -= p->ISPD_packetDataSizeIn;
	    credits++;
	}
    ThreadVSem(creditSem);
    if (credits)
	IrCommAdvanceTTPCredit(p, credits);
}

static Boolean IrCommRead(word function, IrSerialPortData *p, DriverRegs *r)
{
    StreamToken s = CheckConnection(p) ? 0 : p->ISPD_inStream;
    Boolean carry;
    word got;

    if (!s) {
	r->DR_ax = STREAM_CLOSED;
	r->DR_cx = 0;
	return TRUE;
    }
    ThreadVSem(streamSemaphore);		/* not for a blocking read */
    carry = ThroughStream(function, s, r, r->DR_bx);
    (void) ThreadPSem(streamSemaphore);
    if (function == DR_STREAM_READ_BYTE) {
	if (carry)
	    return TRUE;
	got = 1;
    } else {
	got = (word) r->DR_cx;
	if (!got)
	    return carry;
    }
    HandleCreditCounterRead(p, got);
    return FALSE;
}

static Boolean IrCommWrite(word function, IrSerialPortData *p,
			   DriverRegs *r)
{
    StreamToken s = CheckConnection(p) ? 0 : p->ISPD_outStream;
    Boolean carry;

    if (!s) {
	r->DR_ax = STREAM_CLOSED;
	r->DR_cx = 0;
	return TRUE;
    }
    ThreadVSem(streamSemaphore);
    (void) ThreadPSem(outputSem);
    carry = ThroughStream(function, s, r, r->DR_bx);
    ThreadVSem(outputSem);
    (void) ThreadPSem(streamSemaphore);
    return carry;
}

/* ------------------------------------------------- serial functions */

static Boolean IrCommSetFormat(IrSerialPortData *p, DriverRegs *r)
{
    byte format = (byte) r->DR_ax, mode = (byte) (r->DR_ax >> 8);
    word baud = (word) r->DR_cx;
    byte buf[ENCODED_FORMAT_PARAMS_SIZE + CONTROL_LENGTH_SIZE];
    dword rate;

    if (p->ISPD_clientRole != SR_DCE) {
	p->ISPD_curState.SPS_baud = baud;
	p->ISPD_curState.SPS_format = format;
	p->ISPD_mode = mode;
    }
    if (CheckConnection(p))
	return FALSE;
    /* MapSerialFormatToIrCommFormat: the SerialFormat is the IrCOMM data
     * format, but for the DLAB and break bits */
    rate = IrCommGetDataRate(baud);
    buf[0] = ENCODED_FORMAT_PARAMS_SIZE;
    buf[1] = ICCP_SERVICE_TYPE;
    buf[2] = 1;
    buf[3] = mode == SM_RARE ? ICST_3_WIRE : ICST_9_WIRE;
    buf[4] = ICCP_DATA_FORMAT;
    buf[5] = 1;
    buf[6] = (byte) (format & ~(SF_DLAB | SF_BREAK));
    buf[7] = ICCP_DATA_RATE;
    buf[8] = 4;
    buf[9] = (byte) (rate >> 24);
    buf[10] = (byte) (rate >> 16);
    buf[11] = (byte) (rate >> 8);
    buf[12] = (byte) rate;
    PortEmulatorWriteControlData(p, buf);
    return FALSE;
}

static Boolean IrCommGetFormat(IrSerialPortData *p, DriverRegs *r)
{
    r->DR_ax = p->ISPD_curState.SPS_format | (p->ISPD_mode << 8);
    r->DR_cx = p->ISPD_curState.SPS_baud;
    return FALSE;
}

static Boolean IrCommSetModem(IrSerialPortData *p, DriverRegs *r)
{
    byte al = (byte) r->DR_ax, ah, dl, changed;

    if (p->ISPD_clientRole == SR_DCE) {
	ah = 0;
	if (al & SMC_DSR)
	    ah |= ICDCE_DSR_STATE;
	if (al & SMC_CTS)
	    ah |= ICDCE_CTS_STATE;
	if (al & SMC_DCD)
	    ah |= ICDCE_CD_STATE;
	if (al & SMC_RI)
	    ah |= ICDCE_RI_STATE;
	dl = p->ISPD_curState.SPS_modem;
	p->ISPD_curState.SPS_modem = al;
	changed = (byte) (al ^ dl);
	if (changed & SMC_DSR)
	    ah |= ICDCE_DSR_DELTA;
	if (changed & SMC_CTS)
	    ah |= ICDCE_CTS_DELTA;
	if (changed & SMC_DCD)
	    ah |= ICDCE_CD_DELTA;
	if (changed & SMC_RI)
	    ah |= ICDCE_RI_DELTA;
	p->ISPD_dceSetting = ah;
    } else {
	/* the states of RTS and DTR (bits 1 and 0) are the bits 3 and 2 of
	 * the setting */
	ah = (byte) ((al & (SMC_RTS | SMC_DTR)) << 2);
	dl = p->ISPD_curState.SPS_modem;
	changed = (byte) (al ^ dl);
	if (changed & SMC_RTS)
	    ah |= ICDTE_RTS_DELTA;
	if (changed & SMC_DTR)
	    ah |= ICDTE_DTR_DELTA;
	p->ISPD_dteSetting = ah;
	/* (the asm keeps the bits that changed as the state) */
	p->ISPD_curState.SPS_modem = al;
    }
    if (!CheckConnection(p))
	PortEmulatorSendLineSettings(p);
    return FALSE;
}

static Boolean IrCommGetModem(IrSerialPortData *p, DriverRegs *r)
{
    r->DR_ax = p->ISPD_curState.SPS_modem;
    return FALSE;
}

static Boolean IrCommSetRole(IrSerialPortData *p, DriverRegs *r)
{
    p->ISPD_clientRole = (byte) r->DR_ax;
    if (!CheckConnection(p))
	PortEmulatorSendLineSettings(p);
    return FALSE;
}

/* (the asm does nothing at all unless connected) */
static Boolean IrCommSetFlowControl(IrSerialPortData *p, DriverRegs *r)
{
    word ax = (word) r->DR_ax;
    byte dl = p->ISPD_flow;

    if (ax & SFC_SOFTWARE)
	dl |= IF_SOFTWARE;
    else
	dl &= (byte) ~(IF_SOFTWARE | IF_XON | IF_XOFF | IF_SOFTSTOP);
    if (ax & SFC_HARDWARE)
	dl |= IF_HARDWARE;
    else
	dl &= (byte) ~(IF_HARDWARE | IF_HARDSTOP);
    p->ISPD_stopCtrl = (byte) r->DR_cx;
    p->ISPD_stopSignal = (byte) (r->DR_cx >> 8);
    p->ISPD_flow = dl;
    if (!CheckConnection(p))
	PortEmulatorSendFlowControl(p, dl, p->ISPD_stopCtrl,
				    p->ISPD_stopSignal);
    return FALSE;
}

/* the side: STREAM_READ the input, STREAM_WRITE the output, STREAM_BOTH */
static Boolean IrCommEnableFlowControl(IrSerialPortData *p, DriverRegs *r)
{
    sword side = (sword) r->DR_ax;
    byte dl = p->ISPD_flow | IF_INPUT | IF_OUTPUT;

    if (side & 1)
	dl &= (byte) ~IF_OUTPUT;		/* just READ */
    if (side >= 0)
	dl &= (byte) ~IF_INPUT;			/* not READ or BOTH */
    p->ISPD_flow = dl;
    if (!CheckConnection(p))
	PortEmulatorSendFlowControl(p, dl, p->ISPD_stopCtrl,
				    p->ISPD_stopSignal);
    return FALSE;
}

/* ----------------------------------------------------------- strategy */

/* the serial devices the driver pretends to have */
#define IRCOMM_DEVICE_MAP	(SERIAL_DEVICE_COM1 | SERIAL_DEVICE_COM2 | \
				 SERIAL_DEVICE_COM3 | SERIAL_DEVICE_COM4)

static Boolean Dispatch(word function, IrSerialPortData *p, DriverRegs *r)
{
    switch (function) {
    case DR_STREAM_OPEN:
	return IrCommOpen(r);
    case DR_STREAM_CLOSE:
	IrCommClose(p, (sword) r->DR_ax);
	return FALSE;
    case DR_STREAM_SET_NOTIFY:
	return IrCommSetNotify(p, r);
    case DR_STREAM_GET_ERROR:
    case DR_STREAM_SET_ERROR:
    case DR_STREAM_FLUSH:
    case DR_STREAM_SET_THRESHOLD:
    case DR_STREAM_QUERY:
	return CallStreamDriver(function, p, r);
    case DR_STREAM_READ:
    case DR_STREAM_READ_BYTE:
	return IrCommRead(function, p, r);
    case DR_STREAM_WRITE:
    case DR_STREAM_WRITE_BYTE:
	return IrCommWrite(function, p, r);
    case DR_SERIAL_SET_FORMAT:
	return IrCommSetFormat(p, r);
    case DR_SERIAL_GET_FORMAT:
	return IrCommGetFormat(p, r);
    case DR_SERIAL_SET_MODEM:
	return IrCommSetModem(p, r);
    case DR_SERIAL_GET_MODEM:
	return IrCommGetModem(p, r);
    case DR_SERIAL_SET_FLOW_CONTROL:
	return IrCommSetFlowControl(p, r);
    case DR_SERIAL_ENABLE_FLOW_CONTROL:
	return IrCommEnableFlowControl(p, r);
    case DR_SERIAL_SET_ROLE:
	return IrCommSetRole(p, r);
    case DR_SERIAL_OPEN_FOR_DRIVER:
    case DR_SERIAL_DEFINE_PORT:
    case DR_SERIAL_STAT_PORT:
    case DR_SERIAL_CLOSE_WITHOUT_RESET:
    case DR_SERIAL_REESTABLISH_STATE:
    case DR_SERIAL_PORT_ABSENT:
    case DR_SERIAL_GET_PASSIVE_STATE:
    case DR_SERIAL_GET_MEDIUM:
    case DR_SERIAL_SET_MEDIUM:
    case DR_SERIAL_SET_BUFFER_SIZE:
	return FALSE;			/* IrCommNull */
    default:
	return TRUE;
    }
}

Boolean IrCommStrategy(word function, DriverRegs *r)
{
    IrSerialPortData *p;
    Boolean carry;

    switch (function) {
    case DR_INIT:
	IrCommInit();
	return FALSE;
    case DR_EXIT:
	IrCommExit();
	return FALSE;
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	return FALSE;
    default:
	break;
    }
    if (function == DR_STREAM_GET_DEVICE_MAP) {
	r->DR_ax = IRCOMM_DEVICE_MAP;
	return FALSE;
    }
    if (function > DR_STREAM_OPEN)
	p = UtilsGetPortData((word) r->DR_bx);
    else
	p = &irPort;
    (void) ThreadPSem(streamSemaphore);
    carry = Dispatch(function, p, r);
    ThreadVSem(streamSemaphore);
    return carry;
}

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(IrCommStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
};
