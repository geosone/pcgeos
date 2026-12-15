/*
 * streamCSerial.c -- after streamCSerial.asm: the C routines of the
 * serial driver interface (streamC.h).  The calls that are the stream
 * driver's own (SerialRead, SerialWrite ...) are macros of streamC.h on
 * StreamRead ... (streamCStream.c).
 */
#include "streamCInt.h"

/* SerialLoadDriver: serial.geo of the system directory (the asm's EC
 * version loads SERIALEC.GEO) */
Handle
SerialLoadDriver(void)
{
    GeodeLoadError err;
    GeodeHandle gh;

    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    gh = GeodeUseDriver("serial.geo", SERIAL_PROTO_MAJOR, SERIAL_PROTO_MINOR,
			&err);
    FilePopDir();
    return gh;
}

StreamError
SerialOpen(Handle driver, SerialUnit unit, StreamOpenFlags flags,
	   word inBuffSize, word outBuffSize, word timeout)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = flags;
    r.DR_bx = unit;
    r.DR_cx = inBuffSize;
    r.DR_dx = outBuffSize;
    r.DR_bp = timeout;
    c = SCUCall(driver, DR_STREAM_OPEN, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* the modem notification SerialSetNotify set up is taken away */
static void
SerialNukeCallback(Handle driver, SerialUnit unit)
{
    DriverRegs r;

    SC_CLEAR(r);
    r.DR_ax = SNT_READER | (SNE_MODEM << SNT_EVENT_OFFSET) | SNM_NONE;
    r.DR_bx = unit;
    (void) SCUCall(driver, DR_STREAM_SET_NOTIFY, &r);
}

StreamError
SerialClose(Handle driver, SerialUnit unit, StreamLingerMode linger)
{
    DriverRegs r;
    Boolean c;

    SerialNukeCallback(driver, unit);
    SC_CLEAR(r);
    r.DR_ax = (word) linger;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_STREAM_CLOSE, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* the modem status of the driver on a port's change, the port number in
 * the data word (the asm's SerialCallback) */
static void
SerialCallback(word port, word status, word bpValue)
{
    (void) bpValue;
    if (port / 2 < MAX_NUM_SERIAL_PORT)
	SerialPortStatusMap[port / 2] = (byte) status;
}

/* an even port up to COM8 */
static Boolean
SerialValidatePortNumber(word unit)
{
    return !(unit & 1) && unit <= SERIAL_COM8;
}

/*
 * SerialSetNotify: the modem status of a port: the status the callback
 * has seen; the first call asks the driver for it (the status is unknown
 * until then)
 */
StreamError
SerialSetNotify(Handle driver, StreamToken stream, SerialModemStatus *status)
{
    word ax;

    if (!SCUPrepareForDriverCall(driver) || !SerialValidatePortNumber(stream))
	return STREAM_NO_DEVICE;
    ax = SerialPortStatusMap[stream / 2];
    if ((ax & SERIAL_PORT_STATUS_UNKNOWN) && (ax & SERIAL_PORT_INVALID)) {
	DriverRegs r;

	SC_CLEAR(r);
	r.DR_ax = SNT_READER | (SNE_MODEM << SNT_EVENT_OFFSET) | SNM_ROUTINE;
	r.DR_bx = stream;
	r.DR_bp = stream;
	r.DR_farPtr = (void *) SerialCallback;
	if (SCUCall(driver, DR_STREAM_SET_NOTIFY, &r))
	    return (StreamError) r.DR_ax;
	ax = SERIAL_PORT_STATUS_UNKNOWN;
    }
    *status = (SerialModemStatus) ax;
    return 0;
}

StreamError
SerialFlush(Handle driver, SerialUnit unit, StreamRoles roles)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = roles;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_STREAM_FLUSH, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialSetFormat(Handle driver, SerialUnit unit, SerialFormat format,
		SerialMode mode, SerialBaud baud)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = (byte) format | ((word) (byte) mode << 8);
    r.DR_bx = unit;
    r.DR_cx = baud;
    c = SCUCall(driver, DR_SERIAL_SET_FORMAT, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialGetFormat(Handle driver, SerialUnit unit, SerialFormat *format,
		SerialMode *mode, SerialBaud *baud)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_GET_FORMAT, &r);
    if (!c) {
	*format = (SerialFormat) (byte) r.DR_ax;
	*mode = (SerialMode) (byte) (r.DR_ax >> 8);
	*baud = (SerialBaud) (word) r.DR_cx;
    }
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialSetModem(Handle driver, SerialUnit unit, SerialModem modem)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = (byte) modem;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_SET_MODEM, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialGetModem(Handle driver, SerialUnit unit, SerialModem *modem)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_GET_MODEM, &r);
    if (!c)
	*modem = (SerialModem) (byte) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialOpenForDriver(Handle driver, SerialUnit unit, StreamOpenFlags flags,
		    word inBuffSize, word outBuffSize, word timeout,
		    GeodeHandle owner)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = flags;
    r.DR_bx = unit;
    r.DR_cx = inBuffSize;
    r.DR_dx = outBuffSize;
    r.DR_si = owner;
    r.DR_bp = timeout;
    c = SCUCall(driver, DR_SERIAL_OPEN_FOR_DRIVER, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialSetFlowControl(Handle driver, SerialUnit unit, SerialFlowControl flow,
		     SerialModem modem, SerialModemStatus status)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = flow;
    r.DR_bx = unit;
    r.DR_cx = (byte) modem | ((word) (byte) status << 8);
    c = SCUCall(driver, DR_SERIAL_SET_FLOW_CONTROL, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialDefinePort(Handle driver, word basePort, byte interruptLevel,
		 SerialUnit *unit)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = basePort;
    r.DR_cx = interruptLevel;
    c = SCUCall(driver, DR_SERIAL_DEFINE_PORT, &r);
    if (!c)
	*unit = (SerialUnit) r.DR_bx;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialStatPort(Handle driver, SerialUnit unit, word *interruptLevel,
	       Boolean *portOpen)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_STAT_PORT, &r);
    if (!c) {
	*(byte *) interruptLevel = (byte) r.DR_ax;
	*(byte *) portOpen = (byte) (r.DR_ax >> 8);
    }
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialCloseWithoutReset(Handle driver, SerialUnit unit,
			StreamLingerMode linger)
{
    DriverRegs r;
    Boolean c;

    SerialNukeCallback(driver, unit);
    SC_CLEAR(r);
    r.DR_ax = (word) linger;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_CLOSE_WITHOUT_RESET, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
SerialSetRole(Handle driver, SerialUnit unit, SerialRole role)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = role;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_SERIAL_SET_ROLE, &r);
    return SCUDoneWithDriverCall(c, &r);
}
