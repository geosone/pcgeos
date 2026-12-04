/*
 * serialDrFn.h -- the functions of the serial port driver (the C form
 * of the SerialFunction enum of Include/Internal/serialDr.def), for the
 * callers of its strategy routine (geosdriver.h): the spooler
 * (Library/Spool/Process/processSerial.c).  The types of the ports are
 * in CInclude/serialDr.h; this header is not named serialDr.h so that
 * it does not hide that one where CInclude/Internal comes first in the
 * include path.
 *
 * The register use is that of serialDr.def: the unit in DR_bx.
 */
#ifndef SERIALDRFN_H
#define SERIALDRFN_H

#include <Internal/streamDr.h>

/* SerialFunction: after the last StreamFunction (DR_STREAM_QUERY) */
#define DR_SERIAL_SET_FORMAT		34	/* al: SerialFormat, ah:
						 * SerialMode, cx: baud */
#define DR_SERIAL_GET_FORMAT		36
#define DR_SERIAL_SET_MODEM		38
#define DR_SERIAL_GET_MODEM		40
#define DR_SERIAL_OPEN_FOR_DRIVER	42
#define DR_SERIAL_SET_FLOW_CONTROL	44	/* ax: SerialFlowControl,
						 * cl: stop remote, ch: stop
						 * local */
#define DR_SERIAL_DEFINE_PORT		46
#define DR_SERIAL_STAT_PORT		48
#define DR_SERIAL_CLOSE_WITHOUT_RESET	50

#endif /* SERIALDRFN_H */
