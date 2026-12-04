/*
 * serialMain.c -- the serial driver (serial.geo) in C, beside
 * serialMain.asm: the strategy routine, opening and closing the ports,
 * their passive opens, and the functions that need no interrupt code.
 * See serial.h for what Port32 changed (Port32/ABI.md section 13aw).
 *
 * A port has two SerialPortDatas: com[n] for the active open, which
 * reads and writes, and comPassive[n] for the passive one, which only
 * reads and gives way (is preempted) while the port is open actively.
 * A port's refCount is 2 from its open: one for being open, one for the
 * call in progress; each call to an open port raises it while it runs,
 * the close takes the first away, and the last one out frees the
 * streams and lets the next opener in.
 */
#include "serial.h"
#include <Internal/powerDr.h>

/* SerialPowerInfo, PCMCIAPowerInfo (powerDr.def) */
#define SPI_CONTROLS			0x10
#define SPI_RECEIVE			0x08
#define SPI_TRANSMIT			0x04
#define PCMCIAPI_WAKE_UP_ON_INTERRUPT	0x02
#define PCMCIAPI_NO_POWER_OFF		0x01

SerialPortData com[SERIAL_NUM_PORTS];
SerialPortData comPassive[SERIAL_NUM_PORTS];
word numPorts;
word deviceMap;

#ifdef GEOS_HOST_DOS32
SerialVectorData primaryVec = { NULL, SDI_ASYNC, NULL, MiniSerialInt };
SerialVectorData alternateVec = { NULL, SDI_ASYNC_ALT, NULL, MiniSerialInt };
SerialVectorData weird1Vec = { NULL, 0, NULL, MiniSerialInt };
SerialVectorData weird2Vec = { NULL, 0, NULL, MiniSerialInt };
#else
SerialHostPort serialHost[SERIAL_NUM_PORTS];
SerialVectorData primaryVec, alternateVec, weird1Vec, weird2Vec;
#endif

static DriverInfoStruct *powerDriver;	/* (DriverInfoStruct *) -1: none */

static Boolean SerialStrategy(word function, DriverRegs *r);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(SerialStrategy), DA_CHARACTER, DRIVER_TYPE_STREAM
};

/* ------------------------------------------------------------ the ports */

/* the SerialPortData of a unit (SerialPortNum, maybe | SERIAL_PASSIVE);
 * NULL if there is no such unit */
SerialPortData *SerialGetPortData(word unit)
{
    word n = (word) (unit & ~SERIAL_PASSIVE);

    if ((n & 1) || n > SERIAL_COM8)
	return NULL;
    return (unit & SERIAL_PASSIVE) ? &comPassive[n / 2] : &com[n / 2];
}

static void CopyState(SerialPortState *to, const SerialPortState *from)
{
    ghal_crit_enter();
    *to = *from;
    ghal_crit_leave();
}

/* ----------------------------------------------------- the power driver */

/* SerialCallPowerDriver: the call, if there is a power driver; TRUE if
 * it refused */
static Boolean SerialCallPowerDriver(word function, DriverRegs *r)
{
    if (!powerDriver) {
	GeodeHandle gh = GeodeGetDefaultDriver(GDDT_POWER_MANAGEMENT);

	powerDriver = gh ? GeodeInfoDriver(gh) : (DriverInfoStruct *) -1;
    }
    if (powerDriver == (DriverInfoStruct *) -1)
	return FALSE;
    return ((DriverStrategy *) (void *) powerDriver->DIS_strategy)
	(function, r);
}

/* NotifyPowerDriver: the port is on (or off) */
static Boolean NotifyPowerDriver(SerialPortData *spd, Boolean on)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_cx = on;
    if (spd->SPD_socket != -1) {
	r.DR_ax = PDT_PCMCIA_SOCKET;
	r.DR_bx = (word) spd->SPD_socket;
	r.DR_dx = (spd->SPD_passive & SPS_PASSIVE) ?
	    PCMCIAPI_WAKE_UP_ON_INTERRUPT : PCMCIAPI_NO_POWER_OFF;
    } else {
	/* the 0-based index; the passive bit, shifted arithmetically,
	 * in the two high bits (as the asm's sar) */
	r.DR_ax = PDT_SERIAL_PORT;
	r.DR_bx = (word) ((sword) spd->SPD_portNum >> 1);
	r.DR_dx = SPI_CONTROLS;
	if (spd->SPD_ien & SIEN_DATA_AVAIL)
	    r.DR_dx |= SPI_RECEIVE;
	if (spd->SPD_ien & SIEN_TRANSMIT)
	    r.DR_dx |= SPI_TRANSMIT;
    }
    return SerialCallPowerDriver(DR_POWER_DEVICE_ON_OFF, &r);
}

/* SerialBufferPowerChange: the transmitter interrupt changed */
void SerialBufferPowerChange(SerialPortData *spd)
{
    if (spd->SPD_socket == -1)
	(void) NotifyPowerDriver(spd, TRUE);
}

/* ------------------------------------------------------------ vectors */

#ifdef GEOS_HOST_DOS32
/* SerialFindVector: the vector of the port's interrupt level; NULL if
 * the port cannot interrupt or no vector is free */
static SerialVectorData *SerialFindVector(SerialPortData *spd)
{
    byte irq = spd->SPD_irq;

    if (irq == (byte) -1)
	return NULL;
    if (irq == SDI_ASYNC)
	return &primaryVec;
    if (irq == SDI_ASYNC_ALT)
	return &alternateVec;
    if (weird1Vec.SVD_irq == irq || !weird1Vec.SVD_port) {
	weird1Vec.SVD_irq = irq;
	return &weird1Vec;
    }
    if (weird2Vec.SVD_irq == irq || !weird2Vec.SVD_port) {
	weird2Vec.SVD_irq = irq;
	return &weird2Vec;
    }
    return NULL;
}
#endif

/*
 * SerialInitVector: take the interrupt for a port (dos32: the
 * vector's GHAL_IRQ_HW line, the port joins the vector's list; other
 * hosts: the host port is opened and the port takes GHAL_IRQ_SERIAL).
 * TRUE if that failed.
 */
Boolean SerialInitVector(SerialVectorData *vd, SerialPortData *spd)
{
#ifdef GEOS_HOST_DOS32
    Boolean fail = FALSE;

    ghal_crit_enter();
    if (!vd->SVD_port && !vd->SVD_source &&
	ghal_irq_attach(GHAL_IRQ_HW(vd->SVD_irq), vd->SVD_handler, vd,
			&vd->SVD_source) != GHAL_OK)
	fail = TRUE;
    if (!fail) {
	spd->SPD_next = vd->SVD_port;
	vd->SVD_port = spd;
	/* the fast handlers to begin with (no flow control) */
	spd->SPD_handlers = QuickHandlerTbl;
    }
    ghal_crit_leave();
    return fail;
#else
    SerialHostPort *h = spd->SPD_host;

    (void) vd;
    if (!h)
	return TRUE;
    if (!h->SH_port && ghal_serial_open(h->SH_path, &h->SH_port) != GHAL_OK) {
	h->SH_port = NULL;
	return TRUE;
    }
    h->SH_users++;
    spd->SPD_handlers = QuickHandlerTbl;
    spd->SPD_hostLines = (byte) (ghal_serial_get_modem(h->SH_port) &
				 (SMS_DCD | SMS_RING | SMS_DSR | SMS_CTS));
    if (ghal_irq_attach(GHAL_IRQ_SERIAL, SerialHostInt, spd,
			&spd->SPD_hostIrq) != GHAL_OK) {
	spd->SPD_hostIrq = NULL;
	if (!--h->SH_users) {
	    ghal_serial_close(h->SH_port);
	    h->SH_port = NULL;
	}
	return TRUE;
    }
    return FALSE;
#endif
}

/* SerialResetVector: give the interrupt back (the last port on a vector
 * gives up the line; the last user of a host port closes it) */
void SerialResetVector(SerialVectorData *vd, SerialPortData *spd)
{
#ifdef GEOS_HOST_DOS32
    SerialPortData **pp;
    ghal_irq_source *src = NULL;

    ghal_crit_enter();
    for (pp = &vd->SVD_port; *pp; pp = &(*pp)->SPD_next)
	if (*pp == spd) {
	    *pp = spd->SPD_next;
	    break;
	}
    if (!vd->SVD_port) {
	src = vd->SVD_source;
	vd->SVD_source = NULL;
    }
    ghal_crit_leave();
    if (src)
	(void) ghal_irq_detach(src);
#else
    SerialHostPort *h = spd->SPD_host;

    (void) vd;
    if (spd->SPD_hostIrq)
	(void) ghal_irq_detach(spd->SPD_hostIrq);
    spd->SPD_hostIrq = NULL;
    if (h && h->SH_users && !--h->SH_users) {
	ghal_serial_close(h->SH_port);
	h->SH_port = NULL;
    }
#endif
}

/* ---------------------------------------------------- the port's state */

#ifndef GEOS_HOST_DOS32
/* the host port's format and outputs, from the state */
static void SerialHostApply(SerialPortData *spd, const SerialPortState *st)
{
    static const byte parities[8] = {
	GHAL_SERIAL_PARITY_NONE, GHAL_SERIAL_PARITY_ODD,
	GHAL_SERIAL_PARITY_NONE, GHAL_SERIAL_PARITY_EVEN,
	GHAL_SERIAL_PARITY_NONE, GHAL_SERIAL_PARITY_MARK,
	GHAL_SERIAL_PARITY_NONE, GHAL_SERIAL_PARITY_SPACE
    };
    ghal_serial *p = spd->SPD_host ? spd->SPD_host->SH_port : NULL;
    byte f = st->SPS_format;

    if (!p)
	return;
    (void) ghal_serial_set_format(p, st->SPS_baud ? 115200UL / st->SPS_baud :
				  9600, (unsigned) (5 + (f & SF_LENGTH)),
				  parities[(f & SF_PARITY) >> 3],
				  (f & SF_EXTRA_STOP) ? 2 : 1,
				  (f & SF_BREAK) != 0);
    ghal_serial_set_modem(p, ((st->SPS_modem & SMC_DTR) ? GHAL_SERIAL_DTR : 0) |
			  ((st->SPS_modem & SMC_RTS) ? GHAL_SERIAL_RTS : 0));
}
#endif

/* SerialFetchPortStatePC: the registers into the state */
static void SerialFetchPortStatePC(SerialPortData *spd, SerialPortState *st)
{
#ifdef GEOS_HOST_DOS32
    byte fmt = SerialIn(spd, SP_lineCtrl);

    st->SPS_format = fmt;
    SerialOut(spd, SP_lineCtrl, fmt | SF_DLAB);	/* the baud rate */
    st->SPS_baud = (word) (SerialIn(spd, SP_divLow) |
			   (SerialIn(spd, SP_divHigh) << 8));
    SerialOut(spd, SP_lineCtrl, fmt);
    st->SPS_modem = SerialIn(spd, SP_modemCtrl);
    st->SPS_ien = SerialIn(spd, SP_ien);
#else
    /* a host port has no state of its own worth keeping: 9600 8N1,
     * the outputs down */
    (void) spd;
    st->SPS_baud = SB_9600;
    st->SPS_format = SERIAL_LENGTH_8;
    st->SPS_modem = 0;
    st->SPS_ien = 0;
#endif
}

/*
 * SerialFetchPortState: the port's state as found, for the close; the
 * port's interrupt level found if it is not known yet.  TRUE if the port
 * is not there (*err).
 */
static Boolean SerialFetchPortState(SerialPortData *spd, word *err)
{
    SerialPortData *other;

    ghal_crit_enter();
    SerialFetchPortStatePC(spd, &spd->SPD_initState);
    ghal_crit_leave();
    if (spd->SPD_irq != (byte) -1)
	return FALSE;
    if (SerialCheckPort(spd, spd->SPD_portNum)) {
	/* gone: out of the device map */
	deviceMap &= (word) ~(1 << (spd->SPD_portNum & ~SERIAL_PASSIVE));
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    other = spd->SPD_otherPortData;
    other->SPD_base = spd->SPD_base;
    other->SPD_irq = spd->SPD_irq;
    return FALSE;
}

/* SerialInitHWPC: the port ready for business (bufSize: the input
 * stream's; a small one is a mouse's, which gets no FIFO) */
static void SerialInitHWPC(SerialPortData *spd, word bufSize)
{
#ifdef GEOS_HOST_DOS32
    byte iid;

    /* pending interrupts out of the way */
    (void) SerialIn(spd, SP_status);
    (void) SerialIn(spd, SP_data);
    (void) SerialIn(spd, SP_iid);
    (void) SerialIn(spd, SP_modemStatus);
    /* a FIFO? */
    SerialOut(spd, SP_iid, SERIAL_FIFO_ON);
    iid = SerialIn(spd, SP_iid);
    if (iid & SIID_FIFO_MODE) {
	/* a 16550 (not A) has the field 2: its FIFOs fail; small input
	 * buffers are a mouse's, which a FIFO makes jerky */
	if ((iid & SIID_FIFO_MODE) != SIID_FIFO_MODE || bufSize <= 16)
	    SerialOut(spd, SP_iid, 0);
	else
	    spd->SPD_flags |= SPF_FIFO;
    }
#else
    (void) bufSize;
    if (spd->SPD_host && spd->SPD_host->SH_port)
	ghal_serial_flush(spd->SPD_host->SH_port, TRUE, FALSE);
    SerialHostApply(spd, &spd->SPD_curState);
#endif
    /* DTR and RTS up: most things like them so */
    SerialWriteModemCtrl(spd, SMC_OUT2 | SMC_DTR | SMC_RTS);
    /* time for things to react to DTR (a serial -> parallel converter
     * that powers up from it) */
    TimerSleep(3);
    /* data and errors; transmit once there is something to send,
     * modem status once someone cares */
    spd->SPD_ien = SIEN_DATA_AVAIL | SIEN_LINE_ERR;
    SerialWriteIEN(spd);
}

/* SerialResetPortPC: the registers from a state (the initial one at
 * the close, the current one to reestablish it) */
static void SerialResetPortPC(SerialPortData *spd, const SerialPortState *st)
{
#ifdef GEOS_HOST_DOS32
    /* OUT2 first: degating the chip may make a spurious interrupt, which
     * we still field */
    SerialOut(spd, SP_modemCtrl, st->SPS_modem);
    SerialOut(spd, SP_ien, st->SPS_ien);
    SerialOut(spd, SP_lineCtrl, st->SPS_format | SF_DLAB);
    SerialOut(spd, SP_divLow, st->SPS_baud & 0xff);
    SerialOut(spd, SP_divHigh, st->SPS_baud >> 8);
    SerialOut(spd, SP_lineCtrl, st->SPS_format);
    if (!(spd->SPD_flags & SPF_FIFO))
	return;
    if (st == &spd->SPD_curState)
	SerialOut(spd, SP_iid, SERIAL_FIFO_ON);
    else if ((spd->SPD_passive & SPS_PASSIVE) ||
	     !SerialIsOpen(spd->SPD_otherPortData))
	SerialOut(spd, SP_iid, 0);	/* no passive open left */
#else
    SerialHostApply(spd, st);
#endif
}

/* SerialReestablishState: the port as it was set, after power was lost
 * (DR_SERIAL_REESTABLISH_STATE) */
void SerialReestablishState(SerialPortData *spd)
{
    spd->SPD_flags &= ~SPF_PORT_GONE;
    spd->SPD_curState.SPS_ien |= SIEN_TRANSMIT;
    SerialBufferPowerChange(spd);
    ghal_crit_enter();
    SerialResetPortPC(spd, &spd->SPD_curState);
    ghal_crit_leave();
#ifndef GEOS_HOST_DOS32
    SerialWriteIEN(spd);
#endif
}

/* SerialResetPort: the port as found at the open */
void SerialResetPort(SerialPortData *spd)
{
    (void) NotifyPowerDriver(spd, FALSE);
    ghal_crit_enter();
    SerialResetPortPC(spd, &spd->SPD_initState);
    ghal_crit_leave();
}

/* -------------------------------------------------------- open, close */

/* SerialPassiveNotify of a preemption */
static void SerialPreemptPassive(SerialPortData *passive)
{
    passive->SPD_passive |= SPS_PREEMPTED;
    SerialPassiveNotify(passive, SPNS_PREEMPTED | SPNS_PREEMPTED_CHANGED);
}

/* SerialInitInput: the input stream; TRUE if it could not be made */
static Boolean SerialInitInput(SerialPortData *spd, GeodeHandle owner,
			       word size, word *err)
{
    DriverRegs r;

    spd->SPD_lowWater = (word) (size / 4);
    /* no flow control if the buffer is too small (high water: all) */
    spd->SPD_highWater = size;
    if ((sword) (size - spd->SPD_lowWater) > 0)
	spd->SPD_highWater = (word) (size - spd->SPD_lowWater);
    spd->SPD_byteMask = 0x7f;
    spd->SPD_mode = SF_INPUT | SF_OUTPUT | SF_SOFTWARE;

    memset(&r, 0, sizeof(r));
    r.DR_ax = size;
    r.DR_bx = owner;
    r.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &r)) {
	*err = (word) r.DR_ax;
	return TRUE;
    }
    spd->SPD_inStream = (StreamToken) r.DR_bx;
    /* told when the stream drained below the low-water mark, but only
     * once an XOFF went out (StopIncomingData turns it on) */
    r.DR_ax = STREAM_WRITE;
    r.DR_cx = (word) (size - spd->SPD_lowWater);
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &r);
    r.DR_bx = spd->SPD_inStream;
    r.DR_ax = (SNE_DATA << SNT_EVENT_OFFSET) | SNM_NONE;
    r.DR_bp = spd->SPD_portNum;
    r.DR_farPtr = (void *) ResumeIncomingData;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
    return FALSE;
}

/* SerialCopyPassiveData: the passive port gives way to the active one,
 * with what it received */
static void SerialCopyPassiveData(SerialPortData *active,
				  SerialPortData *passive)
{
    StreamData *sd;
    word n;
    DriverRegs r;

    SerialResetVector(passive->SPD_vector, passive);
    /* (not SD_reader.SSD_sem: reads change it) */
    sd = StreamDataOf(passive->SPD_inStream);
    n = (word) (sd->SD_writer.SSD_ptr - SD_DATA_OFFSET);
    if (!n)
	return;
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_NO_BLOCK;
    r.DR_bx = active->SPD_inStream;
    r.DR_cx = n;
    r.DR_dsSi = StreamBuffer(sd) + SD_DATA_OFFSET;
    (void) StreamStrategy(DR_STREAM_WRITE, &r);
    r.DR_bx = passive->SPD_inStream;
    r.DR_ax = STREAM_READ;
    (void) StreamStrategy(DR_STREAM_FLUSH, &r);
    /* empty means both pointers equal */
    sd->SD_writer.SSD_ptr = sd->SD_reader.SSD_ptr = SD_DATA_OFFSET;
}

/* SerialInitOutput: the output stream (none for a passive port); an
 * open passive port gives way.  TRUE if it could not be made. */
static Boolean SerialInitOutput(SerialPortData *spd, GeodeHandle owner,
				word size, word *err)
{
    DriverRegs r;
    SerialPortData *passive;

    if (spd->SPD_passive & SPS_PASSIVE)
	return FALSE;
    memset(&r, 0, sizeof(r));
    r.DR_ax = size;
    r.DR_bx = owner;
    r.DR_cx = HF_FIXED;
    if (StreamStrategy(DR_STREAM_CREATE, &r)) {
	*err = (word) r.DR_ax;
	return TRUE;
    }
    spd->SPD_outStream = (StreamToken) r.DR_bx;
    /* told whenever something is written (threshold 0: a general
     * notification, the first one right away; SerialNotify knows) */
    r.DR_ax = SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    r.DR_bp = spd->SPD_portNum;
    r.DR_farPtr = (void *) SerialNotify;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &r);
    r.DR_bx = spd->SPD_outStream;
    r.DR_ax = (dword) STREAM_READ;
    r.DR_cx = 0;
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &r);
    passive = spd->SPD_otherPortData;
    if (SerialIsOpen(passive))
	SerialCopyPassiveData(spd, passive);
    return FALSE;
}

static void DestroyStream(StreamToken token)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = token;
    (void) StreamStrategy(DR_STREAM_DESTROY, &r);
}

/*
 * SerialInitPort: a newly opened port ready (the streams, the
 * interrupt, the hardware); TRUE if it failed (*err), the port free
 * again.
 */
static Boolean SerialInitPort(SerialPortData *spd, GeodeHandle owner,
			      word inSize, word outSize, word *err)
{
    if (NotifyPowerDriver(spd, TRUE)) {
	*err = STREAM_POWER_ERROR;
	goto failed;
    }
    if (spd->SPD_socket != -1 && SerialCheckExists(spd->SPD_base)) {
	*err = STREAM_NO_DEVICE;
	goto failed;
    }
    /* (a preempted passive port had its state fetched already) */
    if (!(spd->SPD_passive & SPS_PREEMPTED)) {
	if (SerialFetchPortState(spd, err))
	    goto failed;
	CopyState(&spd->SPD_curState, &spd->SPD_initState);
    }
    /* a passive port's buffer one larger: it holds what was asked for
     * and still tells when it is full */
    if (spd->SPD_passive & (SPS_PASSIVE | SPS_PREEMPTED))
	inSize++;
    if (SerialInitInput(spd, owner, inSize, err))
	goto failed;
    if (SerialInitOutput(spd, owner, outSize, err)) {
	DestroyStream(spd->SPD_inStream);
	spd->SPD_inStream = 0;
	goto failed;
    }
#ifdef GEOS_HOST_DOS32
    spd->SPD_vector = SerialFindVector(spd);
    if (!spd->SPD_vector) {
	*err = STREAM_NO_DEVICE;
	goto freeStreams;
    }
#else
    spd->SPD_vector = NULL;
#endif
    if (!(spd->SPD_passive & SPS_PREEMPTED)) {
	if (SerialInitVector(spd->SPD_vector, spd)) {
	    *err = STREAM_NO_DEVICE;
	    goto freeStreams;
	}
	SerialInitHWPC(spd, inSize);
    }
    return FALSE;

freeStreams:
    DestroyStream(spd->SPD_inStream);
    spd->SPD_inStream = 0;
    if (spd->SPD_outStream)
	DestroyStream(spd->SPD_outStream);
    spd->SPD_outStream = 0;
failed:
    KSemV(&spd->SPD_openSem);
    (void) NotifyPowerDriver(spd, FALSE);
    return TRUE;
}

/*
 * SerialPassiveOpen: a passive open; preempted at once if the port is
 * open actively (STREAM_ACTIVE_IN_USE, but open).  TRUE if it failed
 * (*err).
 */
static Boolean SerialPassiveOpen(SerialPortData *spd, GeodeHandle owner,
				 word inSize, word *err)
{
    SerialPortData *active = spd->SPD_otherPortData;

    if (!spd->SPD_base) {
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (KSemP(&spd->SPD_openSem, 0) != SE_NO_ERROR) {
	*err = STREAM_DEVICE_IN_USE;
	return TRUE;
    }
    spd->SPD_refCount = 2;
    spd->SPD_passive &= ~(SPS_BUFFER_FULL | SPS_PREEMPTED);
    if (SerialIsOpen(active))
	spd->SPD_passive |= SPS_PREEMPTED;
    if (SerialInitPort(spd, owner, inSize, 0, err))
	return TRUE;
    if (!(spd->SPD_passive & SPS_PREEMPTED))
	return FALSE;
    /* the active port's state is the passive one's, now and at the end */
    CopyState(&spd->SPD_initState, &active->SPD_initState);
    CopyState(&spd->SPD_curState, &spd->SPD_initState);
    *err = STREAM_ACTIVE_IN_USE;
    return TRUE;
}

/*
 * SerialDrOpen: DR_STREAM_OPEN, DR_SERIAL_OPEN_FOR_DRIVER: ax
 * StreamOpenFlags, bx the unit, cx and dx the sizes of the input and
 * output buffers, bp the timeout (SOF_TIMEOUT), si the owner
 * (DR_SERIAL_OPEN_FOR_DRIVER)
 */
static Boolean SerialDrOpen(word function, DriverRegs *r, SerialPortData *spd)
{
    word flags = (word) r->DR_ax, err = 0;
    GeodeHandle owner = function == DR_SERIAL_OPEN_FOR_DRIVER ?
	(GeodeHandle) r->DR_si : GeodeGetProcessHandle();
    SerialPortData *passive;

    if (!spd->SPD_base) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (spd->SPD_passive & SPS_PASSIVE) {
	if (SerialPassiveOpen(spd, owner, (word) r->DR_cx, &err)) {
	    r->DR_ax = err;
	    return TRUE;
	}
	return FALSE;
    }
    if (flags & (STREAM_OPEN_NO_BLOCK | STREAM_OPEN_TIMEOUT)) {
	dword timeout = (flags & STREAM_OPEN_TIMEOUT) ? (word) r->DR_bp : 0;

	if (KSemP(&spd->SPD_openSem, timeout) != SE_NO_ERROR) {
	    r->DR_ax = STREAM_DEVICE_IN_USE;
	    return TRUE;
	}
    } else
	(void) KSemP(&spd->SPD_openSem, SEM_FOREVER);
    /* one for being open, one for this call */
    spd->SPD_refCount = 2;
    passive = spd->SPD_otherPortData;
    if (SerialIsOpen(passive))
	SerialPreemptPassive(passive);
    if (SerialInitPort(spd, owner, (word) r->DR_cx, (word) r->DR_dx, &err)) {
	r->DR_ax = err;
	return TRUE;
    }
    return FALSE;
}

/*
 * SerialDrClose: DR_STREAM_CLOSE: ax STREAM_LINGER (the output first
 * goes out) or STREAM_DISCARD (a passive port: always discard)
 */
static void SerialDrClose(SerialPortData *spd, word linger)
{
    byte ien;
    SerialPortData *passive;

    if (spd->SPD_passive & SPS_PASSIVE)
	linger = STREAM_DISCARD;
    /* only transmit (and modem) interrupts while lingering; none at all
     * when discarding, so the interrupt code uses no dead stream; still
     * data while output is stopped, for the XON that restarts it */
    ghal_crit_enter();
    ien = (byte) (linger ? spd->SPD_ien & (SIEN_MODEM | SIEN_TRANSMIT) : 0);
    if (linger && (spd->SPD_mode & SF_SOFTSTOP))
	ien |= SIEN_DATA_AVAIL;
    if (!(spd->SPD_passive & SPS_PREEMPTED)) {
	spd->SPD_ien = ien;
	SerialWriteIEN(spd);
    }
    ghal_crit_leave();
    /* the streams go; SerialStrategy frees them when the refCount says
     * so */
    (void) StreamShutdown(spd->SPD_inStream, STREAM_DISCARD);
    if (!(spd->SPD_passive & SPS_PASSIVE))
	(void) StreamShutdown(spd->SPD_outStream, (sword) linger);
#ifndef GEOS_HOST_DOS32
    /* lingering: what is in the host port's ring goes out too (for ten
     * seconds at most) */
    if (linger && !(spd->SPD_passive & SPS_PREEMPTED) && spd->SPD_host &&
	spd->SPD_host->SH_port) {
	word tries = 600;

	while (tries-- && ghal_serial_tx_pending(spd->SPD_host->SH_port))
	    TimerSleep(1);
    }
#endif
    if (spd->SPD_passive & SPS_PREEMPTED) {
	/* no hardware of ours; the active port resets it to what the
	 * passive one found */
	CopyState(&spd->SPD_otherPortData->SPD_initState,
		  &spd->SPD_initState);
	spd->SPD_refCount--;
	return;
    }
    ghal_crit_enter();
    spd->SPD_ien = 0;
    SerialWriteIEN(spd);
    spd->SPD_modemEvent.SN_type = SNM_NONE;
    ghal_crit_leave();
    /* the port as found before the vector goes (a floating IRQ line may
     * interrupt spuriously; the interrupt code copes) */
    SerialResetPort(spd);
    SerialResetVector(spd->SPD_vector, spd);
    if (!(spd->SPD_passive & SPS_PASSIVE)) {
	passive = spd->SPD_otherPortData;
	if (SerialIsOpen(passive)) {
	    /* the passive port is back in business */
	    passive->SPD_passive &= ~SPS_PREEMPTED;
	    if (!SerialInitVector(passive->SPD_vector, passive))
		SerialInitHWPC(passive, 0xffff);
	    SerialPassiveNotify(passive, SPNS_PREEMPTED_CHANGED);
	}
    }
    spd->SPD_refCount--;
}

/* DR_SERIAL_CLOSE_WITHOUT_RESET: closed, the port left as it is (but
 * with no interrupts on) */
static void SerialDrCloseWithoutReset(SerialPortData *spd, word linger)
{
    CopyState(&spd->SPD_initState, &spd->SPD_curState);
    spd->SPD_initState.SPS_ien = 0;
    SerialDrClose(spd, linger);
}

/* -------------------------------------------------- notifiers, streams */

/* SerialSetNotificationEvent: a notifier of ours; returns SNT_HOW */
static byte SerialSetNotificationEvent(StreamNotifier *n, DriverRegs *r)
{
    n->SN_type = (byte) (r->DR_ax & SNT_HOW);
    n->SN_dest.SND_routine = r->DR_farPtr;
    if (n->SN_type == SNM_MESSAGE)
	n->SN_dest.SND_message = ConstructOptr((Handle) r->DR_cx,
					       (ChunkHandle) r->DR_dx);
    n->SN_data = (word) r->DR_bp;
    return n->SN_type;
}

/* DR_STREAM_SET_NOTIFY: SNE_MODEM and SNE_PASSIVE are ours, the rest
 * goes to the streams */
static Boolean SerialDrSetNotify(SerialPortData *spd, DriverRegs *r)
{
    word event = (word) ((r->DR_ax & SNT_EVENT) >> SNT_EVENT_OFFSET);
    StreamToken s;

    if (event == SNE_PASSIVE) {
	byte how = SerialSetNotificationEvent(&spd->SPD_passiveEvent, r);
	word status = 0;

	/* what is pending goes out now */
	if (!how || !(spd->SPD_passive & (SPS_PREEMPTED | SPS_BUFFER_FULL)))
	    return FALSE;
	if (spd->SPD_passive & SPS_PREEMPTED)
	    status = SPNS_PREEMPTED | SPNS_PREEMPTED_CHANGED;
	if (spd->SPD_passive & SPS_BUFFER_FULL)
	    status |= SPNS_BUFFER_FULL | SPNS_BUFFER_FULL_CHANGED;
	SerialPassiveNotify(spd, status);
	return FALSE;
    }
    if (event == SNE_MODEM) {
	byte how = SerialSetNotificationEvent(&spd->SPD_modemEvent, r);

	/* the initial state at once */
	SerialNotifyModemNotifierChanged(spd);
	ghal_crit_enter();
	if (how)
	    spd->SPD_ien |= SIEN_MODEM;
	else if (spd->SPD_mode & SF_HARDWARE) {
	    ghal_crit_leave();		/* hardware flow control needs them */
	    return FALSE;
	} else
	    spd->SPD_ien &= ~SIEN_MODEM;
	SerialWriteIEN(spd);
	ghal_crit_leave();
	return FALSE;
    }
    /* errors go to the input stream only */
    s = (r->DR_ax & SNT_READER) ? spd->SPD_inStream : spd->SPD_outStream;
    if (!s)
	return TRUE;
    r->DR_bx = s;
    return StreamStrategy(DR_STREAM_SET_NOTIFY, r);
}

/*
 * SerialHandOff: a call to the stream driver for one stream or both
 * (ax: STREAM_READ, STREAM_WRITE, STREAM_BOTH; a passive port has only
 * its input); the value comes from the output stream's call if there
 * were two
 */
static Boolean SerialHandOff(word function, SerialPortData *spd,
			     DriverRegs *r)
{
    sword side = (sword) r->DR_ax;
    Boolean carry = FALSE;
    DriverRegs w;

    if (spd->SPD_passive & SPS_PASSIVE) {
	side = STREAM_READ;
	if (function == DR_STREAM_FLUSH)
	    spd->SPD_passive &= ~SPS_BUFFER_FULL;
    }
    if (!(side & 1)) {			/* STREAM_WRITE, STREAM_BOTH */
	w = *r;
	if (spd->SPD_outStream) {
	    w.DR_ax = STREAM_WRITE;
	    w.DR_bx = spd->SPD_outStream;
	    carry = StreamStrategy(function, &w);
	}
	if (side >= 0) {
	    *r = w;
	    return carry;
	}
	/* both: the input stream too, the output's value kept */
	{
	    DriverRegs rd = *r;

	    if (spd->SPD_inStream) {
		rd.DR_ax = (dword) STREAM_READ;
		rd.DR_bx = spd->SPD_inStream;
		(void) StreamStrategy(function, &rd);
	    }
	}
	*r = w;
	return carry;
    }
    if (!spd->SPD_inStream)
	return FALSE;
    r->DR_ax = (dword) STREAM_READ;
    r->DR_bx = spd->SPD_inStream;
    return StreamStrategy(function, r);
}

/* DR_STREAM_FLUSH: a passive port's buffer starts at the beginning
 * again */
static Boolean SerialDrFlush(SerialPortData *spd, DriverRegs *r)
{
    Boolean carry = SerialHandOff(DR_STREAM_FLUSH, spd, r);

    if ((spd->SPD_passive & SPS_PASSIVE) && spd->SPD_inStream) {
	StreamData *sd = StreamDataOf(spd->SPD_inStream);

	sd->SD_writer.SSD_ptr = sd->SD_reader.SSD_ptr = SD_DATA_OFFSET;
    }
    return carry;
}

/* DR_STREAM_READ, DR_STREAM_READ_BYTE, DR_STREAM_WRITE,
 * DR_STREAM_WRITE_BYTE */
static Boolean SerialReadWrite(word function, StreamToken s, DriverRegs *r)
{
    if (!s) {
	r->DR_cx = 0;
	return TRUE;
    }
    r->DR_bx = s;
    return StreamStrategy(function, r);
}

/* ------------------------------------------------------- format, modem */

/* SerialSetFormatPC: al the format, cx the baud rate */
static void SerialSetFormatPC(SerialPortData *spd, byte format, word baud)
{
    spd->SPD_curState.SPS_baud = baud;
    spd->SPD_curState.SPS_format = format;
    if (spd->SPD_passive & SPS_PREEMPTED) {
	/* for when the port is ours again */
	SerialPortData *active = spd->SPD_otherPortData;

	active->SPD_initState.SPS_baud = baud;
	active->SPD_initState.SPS_format = format;
	return;
    }
#ifdef GEOS_HOST_DOS32
    /* the format with DLAB, the divisor, the format without (so a DLAB
     * passed does no harm) */
    SerialOut(spd, SP_lineCtrl, format | SF_DLAB);
    SerialOut(spd, SP_divLow, baud & 0xff);
    SerialOut(spd, SP_divHigh, baud >> 8);
    SerialOut(spd, SP_lineCtrl, format & ~SF_DLAB);
#else
    SerialHostApply(spd, &spd->SPD_curState);
#endif
}

/*
 * SerialAdjustFCCommon: a new SerialFlow (dl); the handlers with or
 * without flow control; the transmitter on if a stop may have ended or
 * hardware flow control changed.  Called inside ghal_crit, which it
 * leaves.
 */
static void SerialAdjustFCCommon(SerialPortData *spd, byte mode)
{
    byte changed = (byte) (spd->SPD_mode ^ mode);

    spd->SPD_mode = mode;
    spd->SPD_handlers = (mode & (SF_SOFTWARE | SF_HARDWARE)) ?
	FcHandlerTbl : QuickHandlerTbl;
    if ((changed & (SF_SOFTSTOP | SF_HARDSTOP | SF_HARDWARE)) &&
	!(spd->SPD_passive & SPS_PREEMPTED))
	/* (for a mere change of the modem interrupt this makes one
	 * transmit interrupt too many, which finds nothing to do) */
	SerialEnableTransmit(spd);
    ghal_crit_leave();
}

/* DR_SERIAL_SET_FORMAT: al SerialFormat, ah SerialMode, cx SerialBaud */
static void SerialDrSetFormat(SerialPortData *spd, DriverRegs *r)
{
    byte format = (byte) r->DR_ax, mode = (byte) (r->DR_ax >> 8);
    byte flow, mask;

    ghal_crit_enter();
    SerialSetFormatPC(spd, format, (word) r->DR_cx);
    flow = (byte) (spd->SPD_mode | SF_SOFTWARE);
    mask = 0x7f;			/* cooked */
    if (mode <= SM_RARE) {
	mask = 0xff;
	if (mode == SM_RAW) {
	    /* no software flow control at all; no flow control at all
	     * without the hardware's */
	    flow &= (byte) ~(SF_SOFTWARE | SF_XON | SF_XOFF | SF_SOFTSTOP);
	    if (!(flow & SF_HARDWARE))
		flow &= (byte) ~(SF_OUTPUT | SF_INPUT);
	}
    }
    spd->SPD_byteMask = mask;
    SerialAdjustFCCommon(spd, flow);
}

/* DR_SERIAL_GET_FORMAT: al SerialFormat, ah SerialMode, cx SerialBaud */
static void SerialDrGetFormat(SerialPortData *spd, DriverRegs *r)
{
    byte mode = SM_RAW;

    ghal_crit_enter();
    if (spd->SPD_mode & SF_SOFTWARE)
	mode = spd->SPD_byteMask == 0xff ? SM_RARE : SM_COOKED;
    r->DR_ax = (dword) (spd->SPD_curState.SPS_format | (mode << 8));
    r->DR_cx = spd->SPD_curState.SPS_baud;
    ghal_crit_leave();
}

/* DR_SERIAL_SET_MODEM: al SerialModem (OUT2 always on) */
static void SerialDrSetModem(SerialPortData *spd, DriverRegs *r)
{
    byte modem = (byte) (r->DR_ax | SMC_OUT2);

    if (spd->SPD_passive & SPS_PREEMPTED) {
	spd->SPD_otherPortData->SPD_initState.SPS_modem = modem;
	return;
    }
    SerialWriteModemCtrl(spd, modem);
    /* time for things to react to DTR */
    if (modem & SMC_DTR)
	TimerSleep(3);
}

/* DR_SERIAL_GET_MODEM: al SerialModem */
static void SerialDrGetModem(SerialPortData *spd, DriverRegs *r)
{
#ifdef GEOS_HOST_DOS32
    if (!(spd->SPD_passive & SPS_PREEMPTED)) {
	r->DR_ax = SerialIn(spd, SP_modemCtrl);
	return;
    }
#endif
    r->DR_ax = spd->SPD_curState.SPS_modem;
}

/* DR_SERIAL_SET_FLOW_CONTROL: ax SerialFlowControl, cl the signals to
 * drop to stop the remote (SerialModem), ch the signals whose drop
 * stops us (SerialModemStatus) */
static void SerialDrSetFlowControl(SerialPortData *spd, DriverRegs *r)
{
    byte flow;

    ghal_crit_enter();
    flow = spd->SPD_mode;
    if (r->DR_ax & SFC_SOFTWARE)
	flow |= SF_SOFTWARE;
    else
	flow &= (byte) ~(SF_SOFTWARE | SF_XON | SF_XOFF | SF_SOFTSTOP);
    if (r->DR_ax & SFC_HARDWARE) {
	flow |= SF_HARDWARE;
	spd->SPD_stopCtrl = (byte) r->DR_cx;
	spd->SPD_stopSignal = (byte) (r->DR_cx >> 8);
	spd->SPD_ien |= SIEN_MODEM;
    } else {
	flow &= (byte) ~(SF_HARDWARE | SF_HARDSTOP);
	/* modem interrupts stay on for a modem notifier */
	if (spd->SPD_modemEvent.SN_type == SNM_NONE)
	    spd->SPD_ien &= ~SIEN_MODEM;
    }
    SerialAdjustFCCommon(spd, flow);
}

/* DR_SERIAL_ENABLE_FLOW_CONTROL: ax the side(s) to have it; the other
 * side gets none */
static void SerialEnableFlowControl(SerialPortData *spd, DriverRegs *r)
{
    sword side = (sword) r->DR_ax;
    byte flow;

    ghal_crit_enter();
    flow = (byte) (spd->SPD_mode | SF_INPUT | SF_OUTPUT);
    if (side & 1)			/* STREAM_READ: none for output */
	flow &= (byte) ~(SF_OUTPUT | SF_SOFTSTOP | SF_HARDSTOP);
    if (side >= 0)			/* STREAM_WRITE: none for input; no
					 * XON or XOFF made any more */
	flow &= (byte) ~(SF_INPUT | SF_XOFF | SF_XON);
    SerialAdjustFCCommon(spd, flow);
}

/* --------------------------------------------- the ports, the media */

/* DR_SERIAL_STAT_PORT: al the interrupt level, ah TRUE if open */
static Boolean SerialDrStatPort(DriverRegs *r)
{
    SerialPortData *spd = SerialGetPortData((word) r->DR_bx);
    Boolean carry = TRUE;

    ghal_crit_enter();
    if (spd && spd->SPD_base) {
	r->DR_ax = (dword) (spd->SPD_irq |
			    (SerialIsOpen(spd) ? 0xff00 : 0));
	carry = FALSE;
    }
    ghal_crit_leave();
    return carry;
}

/* DR_SERIAL_GET_PASSIVE_STATE: carry clear if the port may be opened
 * passively; else ax STREAM_NO_DEVICE, STREAM_ACTIVE_IN_USE (it may,
 * but is preempted at once) or STREAM_PASSIVE_IN_USE (cl the
 * SerialPassiveStatus) */
static Boolean SerialGetPassiveState(DriverRegs *r)
{
    SerialPortData *spd = SerialGetPortData((word) r->DR_bx);

    if (!spd || !spd->SPD_base) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    r->DR_cx = (r->DR_cx & ~0xffUL) | spd->SPD_passive;
    if (SerialIsOpen(spd)) {
	r->DR_ax = STREAM_PASSIVE_IN_USE;
	return TRUE;
    }
    if (SerialIsOpen(spd->SPD_otherPortData)) {
	r->DR_ax = STREAM_ACTIVE_IN_USE;
	return TRUE;
    }
    return FALSE;
}

/* DR_SERIAL_GET_MEDIUM: cx the index; dx:ax the MediumType */
static Boolean SerialGetMedium(DriverRegs *r)
{
    SerialPortData *spd = SerialGetPortData((word) (r->DR_bx &
						    ~SERIAL_PASSIVE));
    word i = (word) r->DR_cx;

    if (!spd || !spd->SPD_base || i >= SERIAL_MAX_MEDIA) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (!spd->SPD_medium[i].MET_id && !spd->SPD_medium[i].MET_manuf) {
	r->DR_ax = STREAM_NO_SUCH_MEDIUM;
	return TRUE;
    }
    r->DR_ax = spd->SPD_medium[i].MET_id;
    r->DR_dx = spd->SPD_medium[i].MET_manuf;
    return FALSE;
}

/* SerialNotifyMedia: a MediumSubsystemNotification for each medium of
 * the port */
static void SerialNotifyMedia(SerialPortData *spd, word unit, word notif)
{
    word i;

    for (i = 0; i < SERIAL_MAX_MEDIA; i++) {
	if (!spd->SPD_medium[i].MET_id && !spd->SPD_medium[i].MET_manuf)
	    break;
	/* ax: MUT_INT, bx: the unit, cx:dx the MediumType */
	SysSendNotification(SST_MEDIUM, (SysNotificationType) notif, MUT_INT,
			    unit, spd->SPD_medium[i].MET_manuf,
			    spd->SPD_medium[i].MET_id);
    }
}

/*
 * SerialSetMedium: the media of a port (the active and the passive
 * data); the world is told the old ones went and the new ones came.
 * TRUE if there is no such port (*err).
 */
Boolean SerialSetMedium(word unit, const MediumType *media, word count,
			word *err)
{
    SerialPortData *spd;
    word i;

    unit &= ~SERIAL_PASSIVE;
    spd = SerialGetPortData(unit);
    if (!spd || !spd->SPD_base || count > SERIAL_MAX_MEDIA) {
	*err = STREAM_NO_DEVICE;
	return TRUE;
    }
    SerialNotifyMedia(spd, unit, MESN_MEDIUM_NOT_AVAILABLE);
    for (i = 0; i < SERIAL_MAX_MEDIA; i++) {
	if (i < count)
	    spd->SPD_medium[i] = media[i];
	else
	    spd->SPD_medium[i].MET_id = spd->SPD_medium[i].MET_manuf = 0;
	spd->SPD_otherPortData->SPD_medium[i] = spd->SPD_medium[i];
    }
    SerialNotifyMedia(spd, unit, MESN_MEDIUM_AVAILABLE);
    return FALSE;
}

/* overlapping copy (no memmove in geodes) */
static void MoveBytes(byte *to, const byte *from, word n)
{
    if (to < from)
	while (n--)
	    *to++ = *from++;
    else
	while (n--)
	    to[n] = from[n];
}

/*
 * SerialSetBufferSize: DR_SERIAL_SET_BUFFER_SIZE: ax the stream
 * (STREAM_READ: input), cx the new size.  The data stay (as many as
 * fit, the oldest go); only while no other thread is in the port.
 */
static void SerialAdjustForShrinkage(StreamData *sd, word oldMax,
				     word newMax)
{
    sword keep = (sword) (newMax - SD_DATA_OFFSET) -
	sd->SD_reader.SSD_sem.Sem_value;
    byte *buf = StreamBuffer(sd);

    if (keep < 0) {
	/* too many: the oldest go (the writer's room is set right by
	 * the caller, from the size difference) */
	word p;

	sd->SD_reader.SSD_sem.Sem_value =
	    (sword) (sd->SD_reader.SSD_sem.Sem_value + keep);
	sd->SD_writer.SSD_sem.Sem_value =
	    (sword) (sd->SD_writer.SSD_sem.Sem_value - keep);
	p = (word) (sd->SD_reader.SSD_ptr - keep);
	if (p >= sd->SD_max)
	    p = (word) (p - sd->SD_max + SD_DATA_OFFSET);
	sd->SD_reader.SSD_ptr = p;
    }
    if (sd->SD_writer.SSD_ptr < sd->SD_reader.SSD_ptr) {
	/* wrapped: the part at the end moves down */
	word n;

	if (newMax >= oldMax)
	    return;
	n = (word) (oldMax - sd->SD_reader.SSD_ptr);
	MoveBytes(buf + sd->SD_reader.SSD_ptr - (oldMax - newMax),
		buf + sd->SD_reader.SSD_ptr, n);
	sd->SD_reader.SSD_ptr = (word) (sd->SD_reader.SSD_ptr -
					(oldMax - newMax));
	return;
    }
    if (sd->SD_writer.SSD_ptr <= newMax)
	return;
    /* in one piece (or empty), but in the way: all to the start */
    {
	word n = (word) (sd->SD_writer.SSD_ptr - sd->SD_reader.SSD_ptr);

	MoveBytes(buf + SD_DATA_OFFSET, buf + sd->SD_reader.SSD_ptr, n);
	sd->SD_reader.SSD_ptr = SD_DATA_OFFSET;
	sd->SD_writer.SSD_ptr = (word) (SD_DATA_OFFSET + n);
    }
}

static void SerialAdjustForGrowth(StreamData *sd, word oldMax, word newMax)
{
    byte *buf = StreamBuffer(sd);
    word r = sd->SD_reader.SSD_ptr, n;

    if (newMax <= oldMax || r < sd->SD_writer.SSD_ptr)
	return;
    if (r == sd->SD_writer.SSD_ptr && sd->SD_reader.SSD_sem.Sem_value <= 0)
	return;				/* empty */
    /* wrapped (or full): the end part up to the new end */
    n = (word) (oldMax - r);
    MoveBytes(buf + newMax - n, buf + r, n);
    sd->SD_reader.SSD_ptr = (word) (newMax - n);
}

static Boolean SerialSetBufferSize(SerialPortData *spd, DriverRegs *r)
{
    StreamToken *where = (sword) r->DR_ax == STREAM_READ ?
	&spd->SPD_inStream : &spd->SPD_outStream;
    StreamToken s;
    StreamData *sd;
    word oldMax, newMax;
    sword diff;

    if ((word) r->DR_cx >= 32767) {	/* STREAM_MAX_STREAM_SIZE */
	r->DR_ax = STREAM_BUFFER_TOO_LARGE;
	return TRUE;
    }
    /* no stream meanwhile: the interrupt code drops what comes */
    ghal_crit_enter();
    s = *where;
    *where = 0;
    ghal_crit_leave();
    if (!s || spd->SPD_refCount != 2) {
	*where = s;
	r->DR_ax = STREAM_BUSY;
	return TRUE;
    }
    sd = StreamDataOf(s);
    oldMax = sd->SD_max;
    newMax = (word) (SD_DATA_OFFSET + (word) r->DR_cx);
    SerialAdjustForShrinkage(sd, oldMax, newMax);
    if (!MemReAlloc((MemHandle) s, newMax, 0)) {
	/* as if it grew back to its old size */
	SerialAdjustForGrowth(StreamDataOf(s), newMax, oldMax);
	*where = s;
	r->DR_ax = STREAM_CANNOT_ALLOC;
	return TRUE;
    }
    sd = StreamDataOf(s);
    SerialAdjustForGrowth(sd, oldMax, newMax);
    /* the room changes, the data stay */
    diff = (sword) (newMax - oldMax);
    ghal_crit_enter();
    sd->SD_writer.SSD_sem.Sem_value =
	(sword) (sd->SD_writer.SSD_sem.Sem_value + diff);
    sd->SD_max = newMax;
    *where = s;
    ghal_crit_leave();
    return FALSE;
}

/* ------------------------------------------------------------ strategy */

/* the call of an open port; carry */
static Boolean SerialCall(word function, SerialPortData *spd,
			  DriverRegs *r)
{
    switch (function) {
    case DR_STREAM_CLOSE:
	SerialDrClose(spd, (word) r->DR_ax);
	return FALSE;
    case DR_SERIAL_CLOSE_WITHOUT_RESET:
	SerialDrCloseWithoutReset(spd, (word) r->DR_ax);
	return FALSE;
    case DR_STREAM_SET_NOTIFY:
	return SerialDrSetNotify(spd, r);
    case DR_STREAM_GET_ERROR:
    case DR_STREAM_SET_ERROR:
    case DR_STREAM_SET_THRESHOLD:
    case DR_STREAM_QUERY:
	return SerialHandOff(function, spd, r);
    case DR_STREAM_FLUSH:
	return SerialDrFlush(spd, r);
    case DR_STREAM_READ:
    case DR_STREAM_READ_BYTE:
	return SerialReadWrite(function, spd->SPD_inStream, r);
    case DR_STREAM_WRITE:
    case DR_STREAM_WRITE_BYTE:
	return SerialReadWrite(function, spd->SPD_outStream, r);
    case DR_SERIAL_SET_FORMAT:
	SerialDrSetFormat(spd, r);
	return FALSE;
    case DR_SERIAL_GET_FORMAT:
	SerialDrGetFormat(spd, r);
	return FALSE;
    case DR_SERIAL_SET_MODEM:
	SerialDrSetModem(spd, r);
	return FALSE;
    case DR_SERIAL_GET_MODEM:
	SerialDrGetModem(spd, r);
	return FALSE;
    case DR_SERIAL_SET_FLOW_CONTROL:
	SerialDrSetFlowControl(spd, r);
	return FALSE;
    case DR_SERIAL_REESTABLISH_STATE:
	SerialReestablishState(spd);
	return FALSE;
    case DR_SERIAL_PORT_ABSENT:
	spd->SPD_flags |= SPF_PORT_GONE;
	return FALSE;
    case DR_SERIAL_SET_BUFFER_SIZE:
	return SerialSetBufferSize(spd, r);
    case DR_SERIAL_ENABLE_FLOW_CONTROL:
	SerialEnableFlowControl(spd, r);
	return FALSE;
    case DR_SERIAL_SET_ROLE:
	return FALSE;
    default:
	return TRUE;
    }
}

/* the refCount one down; the last one out frees the streams and lets
 * the next opener in */
static void SerialDecRefCount(SerialPortData *spd)
{
    StreamToken in, out;

    ghal_crit_enter();
    if (--spd->SPD_refCount) {
	ghal_crit_leave();
	return;
    }
    in = spd->SPD_inStream;
    out = spd->SPD_outStream;
    spd->SPD_inStream = spd->SPD_outStream = 0;
    KSemV(&spd->SPD_openSem);
    ghal_crit_leave();
    if (in)
	StreamFree(in);
    if (out)
	StreamFree(out);
}

static Boolean SerialStrategy(word function, DriverRegs *r)
{
    SerialPortData *spd;
    Boolean carry;
    word err;

    switch (function) {
    case DR_INIT:
	return SerialInit();
    case DR_EXIT:
	SerialExit();
	return FALSE;
    case DR_SUSPEND:
	return SerialSuspend();
    case DR_UNSUSPEND:
	SerialUnsuspend();
	return FALSE;
    case DR_STREAM_GET_DEVICE_MAP:
	r->DR_ax = deviceMap;
	return FALSE;
    case DRV_ESC_QUERY_ESC:
	r->DR_ax = 0;
	return FALSE;
    case DR_SERIAL_DEFINE_PORT:
	return SerialDrDefinePort(r);
    case DR_SERIAL_STAT_PORT:
	return SerialDrStatPort(r);
    case DR_SERIAL_GET_PASSIVE_STATE:
	return SerialGetPassiveState(r);
    case DR_SERIAL_GET_MEDIUM:
	return SerialGetMedium(r);
    case DR_SERIAL_SET_MEDIUM:
	if (SerialSetMedium((word) r->DR_bx, (const MediumType *) r->DR_dsSi,
			    (word) r->DR_cx, &err)) {
	    r->DR_ax = err;
	    return TRUE;
	}
	return FALSE;
    default:
	break;
    }
    if (function > DR_SERIAL_SET_ROLE || (function & 1))
	return TRUE;
    spd = SerialGetPortData((word) r->DR_bx);
    if (!spd) {
	r->DR_ax = STREAM_NO_DEVICE;
	return TRUE;
    }
    if (function == DR_STREAM_OPEN || function == DR_SERIAL_OPEN_FOR_DRIVER) {
	/* the refCount down from 2 unless the open failed (a preempted
	 * passive open is open) */
	carry = SerialDrOpen(function, r, spd);
	if (!carry || (word) r->DR_ax == STREAM_ACTIVE_IN_USE)
	    SerialDecRefCount(spd);
	return carry;
    }
    ghal_crit_enter();
    if (!SerialIsOpen(spd)) {
	ghal_crit_leave();
	r->DR_ax = STREAM_CLOSED;
	return TRUE;
    }
    spd->SPD_refCount++;
    ghal_crit_leave();
    carry = SerialCall(function, spd, r);
    SerialDecRefCount(spd);
    return carry;
}
