/*
 * mouseSerCommon.c -- after mouseSerCommon.asm: what the mice on a
 * serial port share (MouseOpenPort, CallSer, MouseClosePort).
 *
 * The asm drivers imported the serial driver ("driver serial" in the
 * .gp); a C geode has no imported drivers (gpgeode), so MouseOpenPort
 * loads serial.geo (SP_SYSTEM, GeodeUseDriver) and MouseClosePort lets
 * it go.  The registers of the strategy routine are a DriverRegs
 * (geosdriver.h), the unit in DR_bx.
 */
#include "mouseSerCommon.h"

#include <initfile.h>
#include <file.h>
#include <string.h>

word mouseUnit = 0xffff;
static GeodeHandle serialHandle;
static DriverInfoStruct *serialDriver;

Boolean CallSer(word function, DriverRegs *r)
{
    r->DR_bx = mouseUnit;
    return DriverCall(serialDriver, function, r);
}

void MouseSetNotify(word event, void *routine)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = SNT_READER_ROUTINE(event);
    r.DR_farPtr = routine;
    (void) CallSer(DR_STREAM_SET_NOTIFY, &r);
}

Boolean MouseOpenPort(word defPort, word inSize, word outSize)
{
    GeodeLoadError err;
    DriverRegs r;
    word port = defPort, n;

    if (!serialHandle) {
	FilePushDir();
	FileSetStandardPath(SP_SYSTEM);
	serialHandle = GeodeUseDriver("serial.geo", 0, 0, &err);
	FilePopDir();
	if (!serialHandle)
	    return TRUE;
	serialDriver = GeodeInfoDriver(serialHandle);
    }
    /* "port" of [mouse]: 1 to 4; the ports step by two */
    if (!InitFileReadInteger("mouse", "port", &n) && (word) (n - 1) < 4)
	port = (word) ((n - 1) * 2);
    /* blocking, no time-out, as the asm */
    mouseUnit = port;
    memset(&r, 0, sizeof(r));
    r.DR_ax = 0;
    r.DR_cx = inSize;
    r.DR_dx = outSize;
    r.DR_si = GeodeGetCodeProcessHandle();
    if (CallSer(DR_SERIAL_OPEN_FOR_DRIVER, &r)) {
	mouseUnit = 0xffff;
	return TRUE;
    }
    return FALSE;
}

void MouseClosePort(void)
{
    DriverRegs r;
    word unit = mouseUnit;

    mouseUnit = 0xffff;
    if (unit != 0xffff && serialDriver) {
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_DISCARD;
	r.DR_bx = unit;
	(void) DriverCall(serialDriver, DR_STREAM_CLOSE, &r);
    }
    if (serialHandle) {
	GeodeFreeDriver(serialHandle);
	serialHandle = 0;
	serialDriver = NULL;
    }
}
