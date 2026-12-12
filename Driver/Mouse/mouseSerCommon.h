/*
 * mouseSerCommon.h -- what the serial mice share (mouseSerCommon.c,
 * after mouseSerCommon.asm): the port of the serial driver they read.
 */
#ifndef MOUSESERCOMMON_H
#define MOUSESERCOMMON_H

#include "mouseCommon.h"

#include <heap.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/strDrInt.h>
#include <Internal/serialDrFn.h>

/* a SerialFormat byte: <0,0,parity,extra stop,length> of the asm */
#define SERIAL_FORMAT(parity, xstop, length) \
    ((byte) (((parity) << SERIAL_FORMAT_PARITY_OFFSET) | \
	     ((xstop) << SERIAL_FORMAT_EXTRA_STOP_OFFSET) | (length)))
#define SL_7BITS	SERIAL_LENGTH_7
#define SL_8BITS	SERIAL_LENGTH_8

/* StreamNotifyType <1, event, SNM_ROUTINE>: the reader's routine */
#define SNT_READER_ROUTINE(event) \
    (SNT_READER | ((event) << SNT_EVENT_OFFSET) | SNM_ROUTINE)

/* the unit open (-1: none) */
extern word mouseUnit;

/*
 * MouseOpenPort: the serial driver loaded and the port of [mouse] port
 * (1-4; defPort, a SerialPortNum, without it) opened for the driver with
 * buffers of inSize and outSize; TRUE (the carry) if it could not be.
 */
Boolean MouseOpenPort(word defPort, word inSize, word outSize);
/* MouseClosePort: the port closed (its output discarded) */
void MouseClosePort(void);
/* CallSer: a function of the serial driver for mouseUnit (DR_bx) */
Boolean CallSer(word function, DriverRegs *r);
/* the reader's routines: the data one (each byte, threshold 1), the
 * error one */
void MouseSetNotify(word event, void *routine);

#endif /* MOUSESERCOMMON_H */
