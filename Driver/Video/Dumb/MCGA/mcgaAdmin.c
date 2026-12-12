/*
 * mcgaAdmin.c -- after mcgaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestMCGA, VidSetMCGA, VidSetInverseMCGA) and mcgaTables.asm
 * (vidTestRoutines, vidSetRoutines).
 *
 * As in the asm: the device is there when the BIOS's display
 * combination (int 10h, 1A00h) is an MCGA or a VGA (7 and up); the
 * mode is BIOS mode 11h, the inverse device draws black as 1s; the
 * screen goes off and on through the BIOS (12h, 36h).  The BIOS calls
 * go through ghal_dos_int.
 *
 * Not taken over: the splash screen check (VS_IGNORE_SPLASH_MODE,
 * SGIT_CURRENT_SIMPLE_GRAPHICS_MODE: the loader of the C kernel shows
 * none, so the mode is always set).  The asm's VidSetInverseMCGA
 * patched SetResetColor for good; here each device set takes its own
 * (DS_inverse).
 */
#include "mcga.h"

/* mcgaConstant.def / vidcomConstant.def */
#define GR02_6448		0x11	/* 640x480 2 colors */
#define ALT_SELECT		0x12
#define VIDEO_SCREEN_ON_OFF	0x36
#define VGA_ENABLE_VIDEO	0
#define VGA_DISABLE_VIDEO	1

/* VidTestMCGA: the display combination code */
static word VidTestMCGA(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = 0x1a00;
    DumbBios(&r);
    if ((byte) r.eax != 0x1a)
	return DP_NOT_PRESENT;
    return (byte) r.ebx >= 7 ? DP_PRESENT : DP_NOT_PRESENT;
}

word VidDevTest(const char *name)
{
    if (DumbEnumerate(mcgaDeviceNames, mcgaNumDevices, name) == 0xffff)
	return DP_INVALID_DEVICE;
    return VidTestMCGA();
}

Boolean VidDevSet(const char *name)
{
    static word curDevice = 0xffff;
    DumbScreen s = { 640, 480, 80, 0xa0000UL, 1, 0, FALSE, FALSE };
    word d = DumbEnumerate(mcgaDeviceNames, mcgaNumDevices, name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    DumbSetVMode(GR02_6448);		/* VidSetMCGA */
    s.DS_inverse = d == VD_IBM_MVGA_INVERSE;
    if (DumbStart(&s))
	return TRUE;
    curDevice = d;
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted, through the BIOS */
void VidDevScreen(Boolean on)
{
    ghal_dos_regs r;

    if (!DumbScreenCount(on))
	return;
    memset(&r, 0, sizeof(r));
    r.eax = (ALT_SELECT << 8) | (on ? VGA_ENABLE_VIDEO : VGA_DISABLE_VIDEO);
    r.ebx = VIDEO_SCREEN_ON_OFF;
    DumbBios(&r);
}
