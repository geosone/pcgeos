/*
 * serialHighSpeed.c -- the serial driver's interrupt code (the NEW_ISR
 * code of serialHighSpeed.asm): the interrupt routine of a vector, the
 * handlers of a port's interrupt types with and without flow control,
 * and the notifications sent once the port is served.
 *
 * dos32: MiniSerialInt is the handler of a GHAL_IRQ_HW line; it serves
 * each port on the vector until its UART has no interrupt pending
 * (GHAL sends the end of interrupt).  The other hosts: SerialHostInt is
 * a port's GHAL_IRQ_SERIAL handler; it asks the host port what happened
 * and calls the same handlers, with the status the UART would show.
 * Both run inside ghal_crit, as the asm ran with interrupts off; the
 * notifications are sent there too (the asm turned them on for that).
 */
#include "serial.h"

static SerialHandler QuickModemStatus, QuickTransmit, QuickReceive;
static SerialHandler HandleModemStatus, HandleTransmit, HandleReceive;
static SerialHandler HandleLineError;

/* in SerialInts order: modem status, transmit, data, line error */
SerialHandler *const QuickHandlerTbl[4] = {
    QuickModemStatus, QuickTransmit, QuickReceive, HandleLineError
};
SerialHandler *const FcHandlerTbl[4] = {
    HandleModemStatus, HandleTransmit, HandleReceive, HandleLineError
};

/* ------------------------------------------------------- modem status */

/* QuickModemStatus: the status for the modem notifier */
static void QuickModemStatus(SerialPortData *spd, byte status)
{
    (void) status;
    spd->SPD_modemStatus = SerialInModemStatus(spd);
    spd->SPD_notifications |= SNN_MODEM;
}

/*
 * HandleModemStatus: the status for the notifier; with hardware flow
 * control the stop signals stop (or restart) the output
 */
static void HandleModemStatus(SerialPortData *spd, byte status)
{
    byte ms = SerialInModemStatus(spd);

    (void) status;
    spd->SPD_modemStatus = ms;
    if (spd->SPD_modemEvent.SN_type != SNM_NONE)
	spd->SPD_notifications |= SNN_MODEM;
    if (!(spd->SPD_mode & SF_HARDWARE) ||
	!(ms & (spd->SPD_stopSignal >> 4)))
	return;				/* none of ours changed */
    if ((ms & spd->SPD_stopSignal) == spd->SPD_stopSignal) {
	/* all up: output may go on */
	if (spd->SPD_mode & SF_HARDSTOP) {
	    spd->SPD_mode &= ~SF_HARDSTOP;
	    spd->SPD_ien |= SIEN_TRANSMIT;
	}
    } else if (spd->SPD_mode & SF_OUTPUT)
	spd->SPD_mode |= SF_HARDSTOP;
}

/* ----------------------------------------------------------- transmit */

/* the output stream ran empty: a lingering close may finish once the
 * transmitter is empty too */
static void TransmitEmpty(SerialPortData *spd, StreamData *sd, byte status)
{
    sd->SD_reader.SSD_data.SN_ack = 0;	/* SerialNotify again */
    spd->SPD_notifications |= SNN_EMPTY;
    if (!(status & SS_TSRE) && (SerialInStatus(spd) & SS_TSRE) == 0)
	return;				/* the interrupt comes again */
    spd->SPD_ien &= ~SIEN_TRANSMIT;
    if (sd->SD_state & SS_LINGERING) {
	sd->SD_state = (byte) ((sd->SD_state & ~SS_LINGERING) | SS_NUKING);
	spd->SPD_notifications |= SNN_DESTROY;
    }
}

/* send up to a FIFO full (or one byte) from the output stream */
static void TransmitBytes(SerialPortData *spd, byte status)
{
    StreamData *sd;
    word n = (spd->SPD_flags & SPF_FIFO) ? FIFO_SIZE : 1;
    byte b;

    if (!spd->SPD_outStream) {
	spd->SPD_ien &= ~SIEN_TRANSMIT;
	return;
    }
    sd = StreamDataOf(spd->SPD_outStream);
#ifndef GEOS_HOST_DOS32
    /* a host port's ring takes more at once */
    n = (word) ghal_serial_tx_room(spd->SPD_host->SH_port);
#endif
    while (n--) {
	if (StreamGetByteNB(sd, &b)) {
	    TransmitEmpty(spd, sd, status);
	    return;
	}
	SerialOutData(spd, b);
	spd->SPD_notifications |= SNN_TRANSMIT;
    }
}

/* QuickTransmit: no flow control */
static void QuickTransmit(SerialPortData *spd, byte status)
{
    TransmitBytes(spd, status);
}

/*
 * HandleTransmit: an XON or XOFF to send goes first (alone); nothing
 * while output is stopped
 */
static void HandleTransmit(SerialPortData *spd, byte status)
{
    if (!(status & SS_THRE))
	return;
    if (spd->SPD_mode & (SF_XOFF | SF_XON)) {
	if (spd->SPD_mode & SF_XOFF) {
	    SerialOutData(spd, XOFF_CHAR);
	    spd->SPD_mode &= ~SF_XOFF;
	} else {
	    SerialOutData(spd, XON_CHAR);
	    spd->SPD_mode &= ~SF_XON;
	}
	if (spd->SPD_mode & (SF_SOFTSTOP | SF_HARDSTOP))
	    spd->SPD_ien &= ~SIEN_TRANSMIT;
	return;
    }
    if (spd->SPD_mode & (SF_SOFTSTOP | SF_HARDSTOP)) {
	spd->SPD_ien &= ~SIEN_TRANSMIT;
	return;
    }
    TransmitBytes(spd, status);
}

/* ------------------------------------------------------------ receive */

/* a byte into the input stream; FALSE if it was full */
static Boolean StoreByte(SerialPortData *spd, StreamData *sd, byte b)
{
    if (StreamPutByteNB(sd, b)) {
	spd->SPD_notifications |= SNN_INPUT_FULL;
	return FALSE;
    }
    spd->SPD_notifications |= SNN_RECEIVE;
    return TRUE;
}

/* QuickReceive: all there is into the input stream */
static void QuickReceive(SerialPortData *spd, byte status)
{
    StreamData *sd = spd->SPD_inStream ? StreamDataOf(spd->SPD_inStream) :
	NULL;

    while (status & SS_DATA_AVAIL) {
	byte b = (byte) (SerialInData(spd) & spd->SPD_byteMask);

	if (sd)
	    (void) StoreByte(spd, sd, b);
	status = SerialInStatus(spd);
    }
}

/*
 * HandleReceive: XON and XOFF from the remote start and stop the
 * output (software flow control); the remote is stopped once the
 * stream fills up to the high-water mark
 */
static void HandleReceive(SerialPortData *spd, byte status)
{
    StreamData *sd = spd->SPD_inStream ? StreamDataOf(spd->SPD_inStream) :
	NULL;

    while (status & SS_DATA_AVAIL) {
	byte b = (byte) (SerialInData(spd) & spd->SPD_byteMask);

	status = SerialInStatus(spd);
	if ((spd->SPD_mode & (SF_SOFTWARE | SF_OUTPUT)) ==
	    (SF_SOFTWARE | SF_OUTPUT)) {
	    if (b == XOFF_CHAR) {
		spd->SPD_mode |= SF_SOFTSTOP;
		spd->SPD_ien &= ~SIEN_TRANSMIT;
		continue;
	    }
	    if (b == XON_CHAR) {
		if (spd->SPD_mode & SF_SOFTSTOP) {
		    spd->SPD_mode &= ~SF_SOFTSTOP;
		    spd->SPD_ien |= SIEN_TRANSMIT;
		}
		continue;
	    }
	}
	if (!sd || !StoreByte(spd, sd, b))
	    continue;
	if ((spd->SPD_mode & SF_INPUT) &&
	    sd->SD_reader.SSD_sem.Sem_value >= (sword) spd->SPD_highWater &&
	    sd->SD_writer.SSD_data.SN_type == SNM_NONE)
	    StopIncomingData(spd);
    }
}

/* --------------------------------------------------------- line error */

static void HandleLineError(SerialPortData *spd, byte status)
{
    spd->SPD_error |= (byte) (status & SERIAL_ERROR);
    spd->SPD_notifications |= SNN_ERROR;
}

/* ------------------------------------------------------- flow control */

/*
 * StopIncomingData: the remote is to stop (an XOFF out, the stop
 * signals dropped); the input stream's writer notifier is on, so we
 * hear when it drained (ResumeIncomingData).  Inside ghal_crit.
 */
void StopIncomingData(SerialPortData *spd)
{
    if (spd->SPD_mode & SF_SOFTWARE) {
	spd->SPD_mode = (byte) ((spd->SPD_mode & ~SF_XON) | SF_XOFF);
	spd->SPD_ien |= SIEN_TRANSMIT;
    }
    if (spd->SPD_mode & SF_HARDWARE)
	SerialWriteModemCtrl(spd, (byte) (spd->SPD_curState.SPS_modem &
					  ~spd->SPD_stopCtrl));
    if (spd->SPD_inStream)
	StreamDataOf(spd->SPD_inStream)->SD_writer.SSD_data.SN_type =
	    SNM_ROUTINE;
}

/*
 * ResumeIncomingData: the input stream's writer data notifier: it
 * drained to the low-water mark, the remote may send again
 */
void _pascal ResumeIncomingData(word data, word value, word side)
{
    SerialPortData *spd = SerialGetPortData(data);

    (void) value;
    (void) side;
    if (spd)
	SerialRestart(spd);
}

/* ------------------------------------------------------ notifications */

/*
 * NotifyClients: what the handlers found, told (the passive owner of a
 * full buffer, errors, data each way, the modem, the destroyer)
 */
void NotifyClients(SerialPortData *spd)
{
    word n;

    while ((n = spd->SPD_notifications) != 0) {
	spd->SPD_notifications = 0;
	if ((n & SNN_INPUT_FULL) && (spd->SPD_passive & SPS_PASSIVE) &&
	    !(spd->SPD_passive & SPS_BUFFER_FULL)) {
	    spd->SPD_passive |= SPS_BUFFER_FULL;
	    SerialPassiveNotify(spd, SPNS_BUFFER_FULL |
				SPNS_BUFFER_FULL_CHANGED);
	}
	if ((n & SNN_ERROR) && spd->SPD_inStream) {
	    DriverRegs r;

	    memset(&r, 0, sizeof(r));
	    r.DR_ax = (dword) STREAM_WRITE;
	    r.DR_bx = spd->SPD_inStream;
	    r.DR_cx = spd->SPD_error;
	    spd->SPD_error = 0;
	    (void) StreamStrategy(DR_STREAM_SET_ERROR, &r);
	}
	if ((n & SNN_RECEIVE) && spd->SPD_inStream) {
	    StreamData *sd = StreamDataOf(spd->SPD_inStream);

	    if (sd->SD_reader.SSD_data.SN_type != SNM_NONE)
		StreamReadDataNotify(sd);
	}
	if ((n & SNN_TRANSMIT) && spd->SPD_outStream) {
	    StreamData *sd = StreamDataOf(spd->SPD_outStream);

	    if (sd->SD_writer.SSD_data.SN_type != SNM_NONE)
		StreamWriteDataNotify(sd);
	}
	if ((n & SNN_MODEM) && spd->SPD_inStream &&
	    spd->SPD_modemEvent.SN_type != SNM_NONE)
	    StreamNotify(StreamDataOf(spd->SPD_inStream),
			 &spd->SPD_modemEvent, STREAM_NOACK,
			 spd->SPD_modemStatus, spd->SPD_portNum);
	if ((n & SNN_DESTROY) && spd->SPD_outStream) {
	    StreamData *sd = StreamDataOf(spd->SPD_outStream);

	    if ((sbyte) sd->SD_useCount <= 0)
		KSemV(&sd->SD_closing);
	}
    }
}

/* ------------------------------------------------- the interrupt routines */

#ifdef GEOS_HOST_DOS32
/*
 * MiniSerialInt: a vector's interrupt: every port on it served until
 * its UART has nothing pending; the IEN written again (a 16450 gives no
 * new interrupt otherwise); then the notifications
 */
void MiniSerialInt(void *vector)
{
    SerialVectorData *vd = vector;
    SerialPortData *spd;

    for (spd = vd->SVD_port; spd; spd = spd->SPD_next) {
	byte iid;
	word loops = 256;

	if (spd->SPD_flags & SPF_PORT_GONE)
	    continue;
	while (!((iid = SerialIn(spd, SP_iid)) & SIID_IRQ) && loops--) {
	    byte status = SerialIn(spd, SP_status);

	    spd->SPD_handlers[(iid & SIID_TYPE) >> 1](spd, status);
	}
	SerialWriteIEN(spd);
    }
    for (spd = vd->SVD_port; spd; spd = spd->SPD_next)
	if (spd->SPD_notifications)
	    NotifyClients(spd);
}
#else
/*
 * SerialHostInt: the port's GHAL_IRQ_SERIAL handler: a host port had
 * events (any port's: each handler looks at its own); served in the
 * UART's order of priority, as long as there is something to do
 */
void SerialHostInt(void *port)
{
    SerialPortData *spd = port;
    ghal_serial *p = spd->SPD_host ? spd->SPD_host->SH_port : NULL;
    unsigned events, errors;
    word loops = 64;

    if (!p || (spd->SPD_flags & SPF_PORT_GONE))
	return;
    events = ghal_serial_events(p, &errors);
    if (errors && (spd->SPD_ien & SIEN_LINE_ERR)) {
	byte status = 0;

	if (errors & GHAL_SERIAL_OVERRUN)
	    status |= SS_OVERRUN;
	if (errors & GHAL_SERIAL_PARITY)
	    status |= SS_PARITY_ERR;
	if (errors & GHAL_SERIAL_FRAMING)
	    status |= SS_FRAME_ERR;
	if (errors & GHAL_SERIAL_BREAK)
	    status |= SS_BREAK;
	spd->SPD_handlers[SI_LINE_ERR](spd, status);
    }
    if ((events & GHAL_SERIAL_MODEM) && (spd->SPD_ien & SIEN_MODEM))
	spd->SPD_handlers[SI_MODEM_STATUS](spd, 0);
    while (loops--) {
	byte status = SerialInStatus(spd);
	Boolean busy = FALSE;

	if ((status & SS_DATA_AVAIL) && (spd->SPD_ien & SIEN_DATA_AVAIL)) {
	    /* (as on a UART: what finds the stream full is dropped) */
	    spd->SPD_handlers[SI_DATA_AVAIL](spd, status);
	    busy = TRUE;
	    status = SerialInStatus(spd);
	}
	if ((status & SS_THRE) && (spd->SPD_ien & SIEN_TRANSMIT)) {
	    byte ien = spd->SPD_ien;
	    word notif = spd->SPD_notifications;

	    spd->SPD_handlers[SI_TRANSMIT](spd, status);
	    busy |= ien != spd->SPD_ien ||
		(spd->SPD_notifications & SNN_TRANSMIT & ~notif) != 0;
	}
	if (!busy)
	    break;
    }
    if (spd->SPD_notifications)
	NotifyClients(spd);
}
#endif
