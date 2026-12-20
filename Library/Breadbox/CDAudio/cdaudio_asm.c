/*
 * cdaudio_asm.c -- the library's calls of the CD audio driver in C,
 * beside cdaudio_asm.asm: the driver is called through its strategy
 * routine (cdados.h), the asm called the entries of the driver's table
 * with a far pointer (DI = 8 drives, 10 version, 12 letters, 16 call).
 * Port32/ABI.md 13eh.
 */
#include <cdados.h>

#include <string.h>

/* the strategy routine of a driver: TRUE (the carry) if it failed */
static Boolean Call(DriverInfoStruct *driver, word function, DriverRegs *r)
{
    if (!driver || !driver->DIS_strategy)
	return TRUE;
    return DriverCall(driver, function, r);
}

byte CDAGetNumberOfDrives(DriverInfoStruct *driver)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    return Call(driver, CDA_GET_NUM_DRIVES, &r) ? 0 : (byte) r.DR_ax;
}

word CDAGetVersion(DriverInfoStruct *driver)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    return Call(driver, CDA_GET_VERSION, &r) ? 0 : (word) r.DR_ax;
}

/* buf: 27 bytes */
void CDAGetDriveLetters(DriverInfoStruct *driver, byte *buf)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_farPtr = buf;
    (void) Call(driver, CDA_GET_DRIVES, &r);
}

void CDACallDevice(DriverInfoStruct *driver, byte driveLetter,
		   CDARequest *rq, void *data, word size)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_cx = driveLetter;
    r.DR_farPtr = rq;
    r.DR_dsSi = data;
    r.DR_dx = size;
    (void) Call(driver, CDA_CALL_DRIVER, &r);
}
