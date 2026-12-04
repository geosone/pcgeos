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
#define DR_SERIAL_REESTABLISH_STATE	52
#define DR_SERIAL_PORT_ABSENT		54
#define DR_SERIAL_GET_PASSIVE_STATE	56	/* bx: unit */
#define DR_SERIAL_GET_MEDIUM		58	/* cx: index; dx:ax: the
						 * MediumType (MET_manuf:
						 * MET_id) */
#define DR_SERIAL_SET_MEDIUM		60	/* DR_dsSi: MediumType[],
						 * cx: how many */
#define DR_SERIAL_SET_BUFFER_SIZE	62	/* ax: side, cx: size */
#define DR_SERIAL_ENABLE_FLOW_CONTROL	64	/* ax: side */
#define DR_SERIAL_SET_ROLE		66	/* al: SerialRole */

/* a passive (read-only, preemptible) open of a port: the unit with
 * SERIAL_PASSIVE */
#define SERIAL_PASSIVE		0x8000
#define SERIAL_MAX_MEDIA	2	/* MediumTypes bound to a port */

/* the serial driver's StreamErrors (STREAM_FIRST_DEV_ERROR on) */
/* (serialDr.h defines it wrongly, as "= ...") */
#undef STREAM_NO_FREE_PORTS
#define STREAM_NO_FREE_PORTS		(STREAM_FIRST_DEV_ERROR + 0)
#define STREAM_PASSIVE_IN_USE		(STREAM_FIRST_DEV_ERROR + 1)
#define STREAM_ACTIVE_IN_USE		(STREAM_FIRST_DEV_ERROR + 2)
#define STREAM_PASSIVE_BUFFER_FULL	(STREAM_FIRST_DEV_ERROR + 3)
#define STREAM_UNSUPPORTED_FORMAT	(STREAM_FIRST_DEV_ERROR + 4)
#define STREAM_NO_SUCH_MEDIUM		(STREAM_FIRST_DEV_ERROR + 5)
#define STREAM_BUSY			(STREAM_FIRST_DEV_ERROR + 6)

/* SerialPassiveStatus */
#define SPS_PREEMPTED		0x04
#define SPS_BUFFER_FULL		0x02
#define SPS_PASSIVE		0x01

/* StreamNotifyEvent: the serial driver's (SNE_MODEM is in serialDr.h) */
#define SNE_PASSIVE		3

/* SerialPassiveNotificationStatus: the SNE_PASSIVE notifier's value */
#define SPNS_PREEMPTED		0x08
#define SPNS_BUFFER_FULL	0x04
#define SPNS_PREEMPTED_CHANGED	0x02
#define SPNS_BUFFER_FULL_CHANGED 0x01

#endif /* SERIALDRFN_H */
