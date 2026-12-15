/*
 * streamCParallel.c -- after streamCParallel.asm: the C routines of the
 * parallel driver interface (streamC.h).  The calls that are the stream
 * driver's own are macros of streamC.h on StreamRead ... and SerialFlush.
 */
#include "streamCInt.h"

/* ParallelLoadDriver: parallel.geo of the system directory */
Handle
ParallelLoadDriver(void)
{
    GeodeLoadError err;
    GeodeHandle gh;

    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    gh = GeodeUseDriver("parallel.geo", SERIAL_PROTO_MAJOR,
			SERIAL_PROTO_MINOR, &err);
    FilePopDir();
    return gh;
}

StreamError
ParallelOpen(Handle driver, ParallelUnit unit, StreamOpenFlags flags,
	     word outBuffSize, word timeout)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = flags;
    r.DR_bx = unit;
    r.DR_dx = outBuffSize;
    r.DR_bp = timeout;
    c = SCUCall(driver, DR_STREAM_OPEN, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
ParallelQuery(Handle driver, ParallelUnit unit, Boolean *printerBusy)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_QUERY, &r);
    if (!c)
	*(word *) printerBusy = (word) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
ParallelMaskError(Handle driver, ParallelUnit unit, ParallelError errorMask)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = errorMask;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_MASK_ERROR, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
ParallelTimeout(Handle driver, ParallelUnit unit, word waitSecs)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = waitSecs;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_TIMEOUT, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* (the asm returns -1 whatever the driver said) */
StreamError
ParallelRestart(Handle driver, ParallelUnit unit, sword resendPending)
{
    DriverRegs r;

    SC_CLEAR(r);
    r.DR_ax = resendPending;
    r.DR_bx = unit;
    (void) SCUCall(driver, DR_PARALLEL_RESTART, &r);
    return (StreamError) -1;
}

StreamError
ParallelVerify(Handle driver, ParallelUnit unit, ParallelError *errorCode)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_VERIFY, &r);
    if (!c)
	*errorCode = (ParallelError) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
ParallelSetInterrupt(Handle driver, ParallelUnit unit,
		     ParallelInterrupt pInt)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = pInt;
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_SET_INTERRUPT, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
ParallelStatPort(Handle driver, ParallelUnit unit, byte *interruptLevel,
		 byte *portOpen)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = unit;
    c = SCUCall(driver, DR_PARALLEL_STAT_PORT, &r);
    if (!c) {
	*interruptLevel = (byte) r.DR_ax;
	*portOpen = (byte) (r.DR_ax >> 8);
    }
    return SCUDoneWithDriverCall(c, &r);
}
