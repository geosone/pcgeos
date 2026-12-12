/*
 * att6300Admin.c -- after att6300Admin.asm (VidScreenOff, VidScreenOn,
 * VidTestATT6300, VidSetATT6300, VidSetGridPad, VidSetTosh3100: the
 * DOS path) and att6300Tables.asm (vidTestRoutines, vidSetRoutines).
 *
 * As in the asm: no test for the devices (DP_CANT_TELL); the mode is
 * BIOS mode 40h (the Toshiba 3100: 74h), the GridPad draws black as 1s;
 * the screen cannot be switched off.  The BIOS calls go through
 * ghal_dos_int.
 *
 * Not taken over: the NT path (NT_DRIVER: GEOSVDD.DLL drawing a window
 * of the NT desktop).  The asm's VidSetGridPad toggled SetResetColor's
 * patch (xor), so setting it twice undid it; here each device set takes
 * its own (DS_inverse).
 */
#include "att6300.h"

/* att6300Constant.def */
#define ATT6300_MODE	0x40
#define TOSH3100_MODE	0x74

word VidDevTest(const char *name)
{
    if (DumbEnumerate(att6300DeviceNames, att6300NumDevices, name) ==
	0xffff)
	return DP_INVALID_DEVICE;
    return DP_CANT_TELL;		/* fake it for now */
}

Boolean VidDevSet(const char *name)
{
    static word curDevice = 0xffff;
    DumbScreen s = { 640, 400, 80, 0xb8000UL, 4, 0x2000, FALSE, FALSE };
    word d = DumbEnumerate(att6300DeviceNames, att6300NumDevices, name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    DumbSetVMode(d == VD_TOSHIBA_3100 ? TOSH3100_MODE : ATT6300_MODE);
    s.DS_inverse = d == VD_GRIDPAD;
    if (DumbStart(&s))
	return TRUE;
    curDevice = d;
    return FALSE;
}

/* VidScreenOff / VidScreenOn: nothing */
void VidDevScreen(Boolean on)
{
    (void) on;
}
