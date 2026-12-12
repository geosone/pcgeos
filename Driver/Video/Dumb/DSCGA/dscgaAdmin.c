/*
 * dscgaAdmin.c -- after dscgaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestDSCGA, VidSetDSCGA) and dscgaTables.asm (vidTestRoutines,
 * vidSetRoutines).
 *
 * As in the asm: no test for the device (DP_CANT_TELL); the mode is
 * BIOS mode 40h, black drawn as 1s; the screen cannot be switched off.
 * The BIOS calls go through ghal_dos_int.  The asm's VidSetDSCGA
 * toggled SetResetColor's patch (xor), so setting the device twice
 * undid it; here it is always inverse (DS_inverse).
 */
#include "dscga.h"

/* dscgaConstant.def */
#define STANDARD_MODE	0x40

word VidDevTest(const char *name)
{
    if (DumbEnumerate(dscgaDeviceNames, dscgaNumDevices, name) == 0xffff)
	return DP_INVALID_DEVICE;
    return DP_CANT_TELL;		/* fake it for now */
}

Boolean VidDevSet(const char *name)
{
    DumbScreen s = { 640, 400, 80, 0xb8000UL, 4, 0x2000, TRUE, FALSE };

    if (DumbEnumerate(dscgaDeviceNames, dscgaNumDevices, name) == 0xffff &&
	!dumbOpen)
	return TRUE;
    DumbSetVMode(STANDARD_MODE);
    return DumbStart(&s);
}

/* VidScreenOff / VidScreenOn: nothing */
void VidDevScreen(Boolean on)
{
    (void) on;
}
