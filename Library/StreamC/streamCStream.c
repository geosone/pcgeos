/*
 * streamCStream.c -- after streamCStream.asm: the C routines of the
 * stream driver interface (streamC.h): each loads the registers of the
 * driver function, calls the driver's strategy routine and returns 0 or
 * the error the driver left in ax (SCUDoneWithDriverCall).  Serial and
 * parallel streams use the same routines.
 *
 * Notification (SetRoutineNotify, SetDataRoutineNotify): the driver
 * calls the routine with the data word it was given in bp; the asm's
 * list of StreamCallbackData that carried the caller's DS to the
 * routine is not needed.
 */
#include "streamCInt.h"

StreamError
StreamGetDeviceMap(Handle driver, word *retInfo)
{
    DriverRegs r;

    SC_CLEAR(r);
    (void) SCUCall(driver, DR_STREAM_GET_DEVICE_MAP, &r);
    *retInfo = (word) r.DR_ax;
    return 0;
}

StreamError
StreamOpen(Handle driver, word buffSize, GeodeHandle owner,
	   HeapFlags heapFlags, StreamToken *stream)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = buffSize;
    r.DR_bx = owner;
    r.DR_cx = (byte) heapFlags;
    c = SCUCall(driver, DR_STREAM_OPEN, &r);
    if (!c)
	*stream = (StreamToken) r.DR_bx;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamClose(Handle driver, StreamToken stream, StreamLingerMode linger)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = (word) linger;
    r.DR_bx = stream;
    c = SCUCall(driver, DR_STREAM_CLOSE, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* (NOT implemented: -1, as the asm) */
StreamError
StreamSetNotify(Handle driver, StreamToken stream, word *status)
{
    (void) driver;
    (void) stream;
    (void) status;
    return (StreamError) -1;
}

StreamError
StreamGetError(Handle driver, StreamToken stream, StreamRoles roles,
	       word *errorCode)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = roles;
    r.DR_bx = stream;
    c = SCUCall(driver, DR_STREAM_GET_ERROR, &r);
    if (!c)
	*errorCode = (word) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamSetError(Handle driver, StreamToken stream, StreamRoles roles,
	       word errorCode)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = roles;
    r.DR_bx = stream;
    r.DR_cx = errorCode;
    c = SCUCall(driver, DR_STREAM_SET_ERROR, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamFlush(Handle driver, StreamToken stream)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_bx = stream;
    c = SCUCall(driver, DR_STREAM_FLUSH, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamSetThreshold(Handle driver, StreamToken stream, StreamRoles roles,
		   word threshold)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = roles;
    r.DR_bx = stream;
    r.DR_cx = threshold;
    c = SCUCall(driver, DR_STREAM_SET_THRESHOLD, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* a short read is the count and the error STREAM_SHORT_READ_WRITE */
StreamError
StreamRead(Handle driver, StreamToken stream, StreamBlocker blocker,
	   word buffSize, byte *buffer, word *numBytesRead)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = blocker;
    r.DR_bx = stream;
    r.DR_cx = buffSize;
    r.DR_dsSi = buffer;
    c = SCUCall(driver, DR_STREAM_READ, &r);
    if (!c || (word) r.DR_ax == STREAM_SHORT_READ_WRITE)
	*numBytesRead = (word) r.DR_cx;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamReadByte(Handle driver, StreamToken stream, StreamBlocker blocker,
	       byte *dataByte)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = blocker;
    r.DR_bx = stream;
    c = SCUCall(driver, DR_STREAM_READ_BYTE, &r);
    if (!c)
	*dataByte = (byte) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamWrite(Handle driver, StreamToken stream, StreamBlocker blocker,
	    word buffSize, byte *buffer, word *numBytesWritten)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = blocker;
    r.DR_bx = stream;
    r.DR_cx = buffSize;
    r.DR_dsSi = buffer;
    c = SCUCall(driver, DR_STREAM_WRITE, &r);
    if (!c)
	*numBytesWritten = (word) r.DR_cx;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamWriteByte(Handle driver, StreamToken stream, StreamBlocker blocker,
		byte dataByte)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = blocker;
    r.DR_bx = stream;
    r.DR_cx = dataByte;
    c = SCUCall(driver, DR_STREAM_WRITE_BYTE, &r);
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamQuery(Handle driver, StreamToken stream, StreamRoles role,
	    word *bytesAvailable)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = role;
    r.DR_bx = stream;
    c = SCUCall(driver, DR_STREAM_QUERY, &r);
    if (!c)
	*bytesAvailable = (word) r.DR_ax;
    return SCUDoneWithDriverCall(c, &r);
}

StreamError
StreamEscLoadOptions(Handle driver, const char *category)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_dsSi = (void *) category;
    c = SCUCall(driver, STREAM_ESC_LOAD_OPTIONS, &r);
    return SCUDoneWithDriverCall(c, &r);
}

/* a notifier of the driver set: type (the low byte of the note, the
 * notification how in SNT_HOW), data in bp, the routine in farPtr or the
 * message's destination in cx:dx; STREAM_CLOSED if the driver refuses */
static StreamError
SetNotifier(Handle driver, StreamToken stream, word note, word how,
	    word data, void *routine, optr dest)
{
    DriverRegs r;
    Boolean c;

    SC_CLEAR(r);
    r.DR_ax = (note & 0xff & ~SNT_HOW) | how;
    r.DR_bx = stream;
    r.DR_bp = data;
    r.DR_farPtr = routine;
    r.DR_cx = OptrToHandle(dest);
    r.DR_dx = OptrToChunk(dest);
    c = SCUCall(driver, DR_STREAM_SET_NOTIFY, &r);
    return c ? STREAM_CLOSED : 0;
}

StreamError
StreamSetMessageNotify(Handle driver, StreamToken stream,
		       StreamNotifyType type, Message msg, optr destination)
{
    return SetNotifier(driver, stream, type, SNM_MESSAGE, msg, NULL,
		       destination);
}

StreamError
StreamSetNoNotify(Handle driver, StreamToken stream, StreamNotifyType type)
{
    return SetNotifier(driver, stream, type, SNM_NONE, 0, NULL, NullOptr);
}

StreamError
StreamSetRoutineNotify(Handle driver, StreamToken stream,
		       StreamNotifyType type, word data,
		       StreamGeneralNotifyRoutine *callback)
{
    StreamError e = StreamSetNoNotify(driver, stream, type);

    if (e)
	return e;
    return SetNotifier(driver, stream, type, SNM_ROUTINE, data,
		       (void *) callback, NullOptr);
}

/* the data event of a side with a threshold; a threshold of 1 is the
 * special routine (a byte at a time, StreamSpecialDataNotifyRoutine) */
StreamError
StreamSetDataRoutineNotify(Handle driver, StreamToken stream,
			   StreamNotifyType type, word data,
			   StreamGeneralNotifyRoutine *callback,
			   word threshold)
{
    StreamError e;
    word note = (type & 0xff & ~SNT_EVENT) | (SNE_DATA << SNT_EVENT_OFFSET);

    e = StreamSetNoNotify(driver, stream, note);
    if (e)
	return e;
    e = StreamSetThreshold(driver, stream,
			   (note & SNT_READER) ? STREAM_READ : STREAM_WRITE,
			   threshold);
    if (e)
	return e;
    return SetNotifier(driver, stream, note, SNM_ROUTINE, data,
		       (void *) callback, NullOptr);
}
