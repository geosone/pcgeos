/*
 * processSerial.c -- the serial port (the C port of processSerial.asm),
 * through the serial port driver (serial.geo, Internal/serialDrFn.h):
 * opening it with the format and flow control of the SerialPortParams,
 * the driver's errors, the data a printer sends back, and
 * SpoolVerifyPrinterPort's test.
 *
 * The driver's strategy routine is kept in serialStrategy for the
 * notifications (spoolVariable.c), as the asm kept it in dgroup.
 *
 * Port32: the asm gave the driver StreamInputHandler as the data
 * notifier of the reading side without a threshold, so the driver
 * called it for each byte; a notifier of a threshold of 1 is a
 * different C routine (StreamSpecialDataNotifyRoutine, streamC.h), so
 * the threshold is set to half the input buffer and the general routine
 * is called once there is that much to read.
 */
#include "spoolLocal.h"
#include <string.h>

#define SERIAL_PARAMS(j) \
    ((j)->SJI_info.JP_portInfo.PPI_params.PP_serial)

/* what InputSerialPort reads at a time (BOGUS_READ_STACK_USAGE) */
#define SERIAL_READ_SIZE	32

static Boolean Call(word function, DriverRegs *r)
{
    return serialStrategy ? serialStrategy(function, r) : TRUE;
}

/* InitSerialPort: the port opened and set up, the notifiers given;
 * TRUE and a PortErrors on an error */
Boolean InitSerialPort(SpoolJobInfo *j, word *portError)
{
    word port = (word) SERIAL_PARAMS(j).SPP_portNum;
    DriverRegs r;

    serialStrategy = j->SJI_stream;

    /* open the port */
    for (;;) {
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_OPEN_NO_BLOCK;
	r.DR_bx = port;
	r.DR_dx = SPOOL_SERIAL_OUTPUT_BUFFER_SIZE;
	r.DR_cx = SPOOL_SERIAL_INPUT_BUFFER_SIZE;
	if (!CallPort(j, DR_STREAM_OPEN, &r))
	    break;
	if (SpoolErrorBox(PERROR_SERIAL_ERR, j->SJI_qHan) ==
	    SPOOL_IC_DISMISS) {
	    *portError = PE_PORT_NOT_OPENED;
	    return TRUE;
	}
    }

    /* the format and the flow control */
    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) ((byte) SERIAL_PARAMS(j).SPP_format |
		      ((word) (byte) SERIAL_PARAMS(j).SPP_mode << 8));
    r.DR_bx = port;
    r.DR_cx = (word) SERIAL_PARAMS(j).SPP_baud;
    CallPort(j, DR_SERIAL_SET_FORMAT, &r);
    memset(&r, 0, sizeof(r));
    r.DR_ax = (byte) SERIAL_PARAMS(j).SPP_flow;
    r.DR_bx = port;
    r.DR_cx = (word) ((byte) SERIAL_PARAMS(j).SPP_stopRem |
		      ((word) (byte) SERIAL_PARAMS(j).SPP_stopLoc << 8));
    CallPort(j, DR_SERIAL_SET_FLOW_CONTROL, &r);

    /* errors to StreamErrorHandler */
    memset(&r, 0, sizeof(r));
    r.DR_ax = (STREAM_EVENT_ERROR << STREAM_TYPE_EVENT_OFFSET) |
	      STREAM_MODE_ROUTINE;
    r.DR_bx = port;
    r.DR_farPtr = (void *) StreamErrorHandler;
    r.DR_bp = j->SJI_qHan;
    CallPort(j, DR_STREAM_SET_NOTIFY, &r);

    /* what comes in to StreamInputHandler, to be read and dropped */
    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) STREAM_ROLES_READER;
    r.DR_bx = port;
    r.DR_cx = SPOOL_SERIAL_INPUT_BUFFER_SIZE / 2;
    CallPort(j, DR_STREAM_SET_THRESHOLD, &r);
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_TYPE_READER |
	      (STREAM_EVENT_DATA << STREAM_TYPE_EVENT_OFFSET) |
	      STREAM_MODE_ROUTINE;
    r.DR_bx = port;
    r.DR_farPtr = (void *) StreamInputHandler;
    r.DR_bp = j->SJI_qHan;
    CallPort(j, DR_STREAM_SET_NOTIFY, &r);

    /* the connection for the printer driver */
    memset(&r, 0, sizeof(r));
    r.DR_cx = port;
    r.DR_si = PPT_SERIAL;
    r.DR_dx = j->SJI_sHan;
    CallPrinter(j, DR_PRINT_SET_STREAM, &r);
    return FALSE;
}

/* ExitSerialPort: closed once the data are out */
void ExitSerialPort(SpoolJobInfo *j)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) STREAM_LINGER;
    r.DR_bx = (word) SERIAL_PARAMS(j).SPP_portNum;
    CallPort(j, DR_STREAM_CLOSE, &r);
}

/* VerifySerialPort: the port is one the driver knows (its device map);
 * TRUE if not */
Boolean VerifySerialPort(PrintPortInfo *portInfo, DriverStrategy *strategy)
{
    word port = (word) portInfo->PPI_params.PP_serial.SPP_portNum;
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    (void) strategy(DR_STREAM_GET_DEVICE_MAP, &r);
    if (port < 16 && ((word) r.DR_ax & (1 << port)))
	return FALSE;
    SpoolErrorBox(SERROR_MISSING_COM_PORT, 0);
    return TRUE;
}

/* ErrorSerialPort: an error of the driver (SerialError), the queue
 * locked.  The user is told; TRUE if the job is to be aborted (the port
 * is closed then, its data dropped). */
Boolean ErrorSerialPort(ChunkHandle queue, word error)
{
    DriverRegs r;
    word answer;

    (void) error;			/* one box for all of them */
    UnlockQueue();
    answer = SpoolErrorBox(PERROR_SERIAL_ERR, queue);
    LockQueue();
    if (answer != SPOOL_IC_DISMISS)
	return FALSE;
    QUEUE(queue)->QI_error = SI_ABORT;
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_DISCARD;
    r.DR_bx = (word) QUEUE(queue)->QI_portInfo.PPI_params.PP_serial
						      .SPP_portNum;
    (void) Call(DR_STREAM_CLOSE, &r);
    return TRUE;
}

/* InputSerialPort: what the printer sent is read and dropped, so that
 * the input buffer does not fill up (and with it hold up hardware flow
 * control).  Port32: the asm passed no count (cx was left over); this
 * reads SERIAL_READ_SIZE bytes at a time until there are none. */
void InputSerialPort(ChunkHandle queue)
{
    byte buf[SERIAL_READ_SIZE];
    DriverRegs r;
    word port = (word) QUEUE(queue)->QI_portInfo.PPI_params.PP_serial
							    .SPP_portNum;

    do {
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_NO_BLOCK;
	r.DR_bx = port;
	r.DR_cx = sizeof(buf);
	r.DR_dsSi = buf;
	if (Call(DR_STREAM_READ, &r))
	    break;
    } while ((word) r.DR_cx == sizeof(buf));
}
