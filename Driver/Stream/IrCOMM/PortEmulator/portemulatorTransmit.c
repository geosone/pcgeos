/*
 * portemulatorTransmit.c -- the output stream to TinyTP packets
 * (portemulatorTransmit.asm).  What the application writes is read by the
 * stream's notifier (PortEmulatorNotify) when there is a packet's worth;
 * a rest is sent when the flush timer ends (the driver's thread).  A
 * packet is the TinyTP header, the control length byte, the control
 * parameters and the data.  Port32/ABI.md 13ii.
 */
#include "../ircommInt.h"

/* SetOutputThreshold: the reader of the output stream is notified when
 * there are count bytes (0: any) */
void SetOutputThreshold(IrSerialPortData *p, word count)
{
    DriverRegs r;

    if (!p->ISPD_outStream)
	return;
    memset(&r, 0, sizeof(r));
    r.DR_ax = (dword) STREAM_READ;
    r.DR_bx = p->ISPD_outStream;
    r.DR_cx = count;
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &r);
}

static word StreamBytes(IrSerialPortData *p)
{
    DriverRegs r;

    if (!p->ISPD_outStream)
	return 0;
    memset(&r, 0, sizeof(r));
    r.DR_ax = (dword) STREAM_READ;
    r.DR_bx = p->ISPD_outStream;
    (void) StreamStrategy(DR_STREAM_QUERY, &r);
    return (word) r.DR_ax;
}

/* the flush timer: running, or not (the thread waits for it) */
static void ResetTimer(IrSerialPortData *p)
{
    p->ISPD_send |= ICSF_TIMER;
    IrCommThreadArm();
}

static void StopTimer(IrSerialPortData *p)
{
    p->ISPD_send &= (byte) ~ICSF_TIMER;
    IrCommThreadArm();
}

/*
 * PortEmulatorSend: one packet of the total bytes in the output stream
 * (as many as fit); returns the number of bytes left in the stream.
 */
static word Send(IrSerialPortData *p, word total)
{
    word overhead = TTP_HEADER_SIZE +
		    ((p->ISPD_send & ICSF_CONTROL) ? 0 : CONTROL_LENGTH_SIZE);
    word toRead = total, chunk = (word) (total + overhead), size;
    byte *buf;
    optr data;
    DriverRegs r;
    word got;

    if (chunk > p->ISPD_packetDataSize) {
	toRead = (word) (p->ISPD_packetDataSize - overhead);
	chunk = p->ISPD_packetDataSize;
    }
    size = (word) ((chunk + 3) & 0xfffc);
    if (HugeLMemAllocLock(vmFile, size, FOREVER_WAIT, &data))
	return total;			/* (the asm does not look) */
    buf = (byte *) LMemDeref(data) + TTP_HEADER_SIZE;
    if (!(p->ISPD_send & ICSF_CONTROL))
	*buf++ = 0;			/* clen = 0 */
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_NO_BLOCK;		/* we know there's enough */
    r.DR_bx = p->ISPD_outStream;
    r.DR_cx = toRead;
    r.DR_dsSi = buf;
    (void) StreamStrategy(DR_STREAM_READ, &r);
    got = (word) r.DR_cx;
    size = got;
    if (!(p->ISPD_send & ICSF_CONTROL))
	size++;				/* account for clen */
    p->ISPD_send &= (byte) ~ICSF_CONTROL;
    HugeLMemUnlock(OptrToHandle(data));
    (void) IrCommDataRequest(p, data, size);
    return (word) (total - got);
}

/*
 * PortEmulatorNotify: the output stream's reader is notified: count
 * bytes are there.  A packet's worth is sent at once; less starts the
 * flush timer (and the threshold is the packet size until it ends).
 */
void _pascal PortEmulatorNotify(word unit, word count, word side)
{
    IrSerialPortData *p = &irPort;

    (void) unit;
    (void) side;
    if (!p->ISPD_outStream)
	return;
    if (count) {
	if (count < p->ISPD_packetDataSize &&
	    !(p->ISPD_send & ICSF_TIMER)) {
	    SetOutputThreshold(p, p->ISPD_packetDataSize);
	    ResetTimer(p);
	} else {
	    word left = count;

	    StopTimer(p);
	    for (;;) {
		left = Send(p, left);
		if (!left) {
		    SetOutputThreshold(p, 0);	/* the stream is empty */
		    break;
		}
		if (left < p->ISPD_packetDataSize) {
		    /* keep the threshold */
		    ResetTimer(p);
		    break;
		}
	    }
	}
    }
    /* the acknowledgment of the notification */
    StreamDataOf(p->ISPD_outStream)->SD_reader.SSD_data.SN_ack = 0;
}

/*
 * PortEmulatorSendDataNow (MSG_IRCOMM_SEND_DATA_NOW): the flush timer
 * ended, the rest of the stream is sent
 */
void PortEmulatorSendDataNow(void)
{
    IrSerialPortData *p = &irPort;
    word n;

    (void) ThreadPSem(outputSem);
    if (!(p->ISPD_send & ICSF_TIMER) || !p->ISPD_outStream)
	goto done;
    n = StreamBytes(p);
    if (n)
	n = Send(p, n);
    if (n) {
	ResetTimer(p);
	goto done;
    }
    SetOutputThreshold(p, 0);
    StopTimer(p);
done:
    ThreadVSem(outputSem);
}

/* PortEmulatorFlushData: all of the output stream is sent (outputSem is
 * ours) */
void PortEmulatorFlushData(IrSerialPortData *p)
{
    word n;

    StopTimer(p);
    n = StreamBytes(p);
    while (n)
	n = Send(p, n);
    SetOutputThreshold(p, 0);
}

/*
 * PortEmulatorWriteControlData: the control parameters (data[0] is the
 * control length, then that many bytes) as a packet of their own: what is
 * in the stream goes first.
 */
void PortEmulatorWriteControlData(IrSerialPortData *p, const byte *data)
{
    DriverRegs r;

    if (!p->ISPD_outStream)
	return;
    (void) ThreadPSem(outputSem);
    PortEmulatorFlushData(p);
    p->ISPD_send |= ICSF_CONTROL;
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_BLOCK;
    r.DR_bx = p->ISPD_outStream;
    r.DR_cx = (word) (data[0] + 1);	/* with clen */
    r.DR_dsSi = (void *) data;
    (void) StreamStrategy(DR_STREAM_WRITE, &r);
    ThreadVSem(outputSem);
}

/*
 * PortEmulatorSendFlowControl: the flow control to the peer; flow is the
 * SerialFlow, ctrl (SerialModem) the signals we drop to stop the remote,
 * signal (SerialModemStatus) those we watch
 */
void PortEmulatorSendFlowControl(IrSerialPortData *p, byte flow, byte ctrl,
				 byte signal)
{
    byte al = (byte) ~(ICFC_ENQ_ACK_INPUT | ICFC_ENQ_ACK_OUTPUT);
    byte buf[4];

    if (!(flow & IF_INPUT))
	al &= (byte) ~(ICFC_XON_XOFF_INPUT | ICFC_RTS_CTS_INPUT |
		       ICFC_DSR_DTR_INPUT);
    /* (the asm has ICFC_DSR_DTR_INPUT in the clause for output) */
    if (!(flow & IF_OUTPUT))
	al &= (byte) ~(ICFC_XON_XOFF_OUTPUT | ICFC_RTS_CTS_OUTPUT |
		       ICFC_DSR_DTR_OUTPUT);
    if (!(flow & IF_SOFTWARE))
	al &= (byte) ~(ICFC_XON_XOFF_INPUT | ICFC_XON_XOFF_OUTPUT);
    if (!(flow & IF_HARDWARE)) {
	al &= (byte) ~(ICFC_RTS_CTS_INPUT | ICFC_RTS_CTS_OUTPUT |
		       ICFC_DSR_DTR_INPUT | ICFC_DSR_DTR_OUTPUT);
    } else {
	if (!(ctrl & SMC_RTS))
	    al &= (byte) ~ICFC_RTS_CTS_INPUT;
	if (!(ctrl & SMC_DTR))
	    al &= (byte) ~ICFC_DSR_DTR_INPUT;
	if (!(signal & SMS_CTS))
	    al &= (byte) ~ICFC_RTS_CTS_OUTPUT;
	if (!(signal & SMS_DSR))
	    al &= (byte) ~ICFC_DSR_DTR_OUTPUT;
    }
    buf[0] = 3;				/* clen + PI + PL + PV */
    buf[1] = ICCP_FLOW_CONTROL;
    buf[2] = 1;
    buf[3] = al;
    PortEmulatorWriteControlData(p, buf);
}
