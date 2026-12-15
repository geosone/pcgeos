/*
 * streamCInt.h -- the internals of the C Stream Driver Library (Port32):
 * what streamCUtils.asm, streamCConstant.def and streamCVariable.def
 * share between the other files.
 *
 * Port32: a driver is called through its strategy routine with a
 * DriverRegs (geosdriver.h) as the other Port32 clients do (Term, Spool):
 * the asm's registers have their DriverRegs fields; a notification
 * routine is a plain C function the driver calls with the data word it
 * was given in bp, so the library has no callback list of its own (the
 * asm's StreamCallbackData chain, which switched DS to the caller's).
 */
#ifndef _STREAMCINT_H_
#define _STREAMCINT_H_

#include <geos.h>
#include <geode.h>
#include <heap.h>
#include <library.h>
#include <driver.h>
#include <geosdriver.h>
#include <file.h>
#include <streamC.h>
#include <Internal/streamDr.h>
#include <Internal/strDrInt.h>
#include <Internal/serialDrFn.h>
#include <Internal/parallDrFn.h>
#include <string.h>

/* the protocol of the stream drivers (STREAM_PROTO_MAJOR+1; Term) */
#define SERIAL_PROTO_MAJOR	(DRIVER_PROTO_MAJOR + 2)
#define SERIAL_PROTO_MINOR	0

#define SERIAL_PORT_STATUS_UNKNOWN	(1 << 15)
#define SERIAL_PORT_INVALID		(1 << 14)
#define MAX_NUM_SERIAL_PORT		8

/* the driver's DriverInfoStruct; NULL for no driver */
DriverInfoStruct *SCUPrepareForDriverCall(Handle driver);
/* the strategy routine of the driver called (the carry: TRUE) */
Boolean SCUCall(Handle driver, word function, DriverRegs *regs);
#define SC_CLEAR(r)	memset(&(r), 0, sizeof(r))

/* the asm's SCUDoneWithDriverCall: 0 if no error, else ax of the driver */
word SCUDoneWithDriverCall(Boolean carry, const DriverRegs *regs);

/* the status of the serial ports (SerialSetNotify) */
extern word SerialPortStatusMap[MAX_NUM_SERIAL_PORT];

#endif
