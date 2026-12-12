/*
 * cgaAdmin.c -- after cgaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestCGA, VidTestCGACompat, VidSetCGA, VidSetInverseCGA,
 * VidSetColorCGA) and cgaTables.asm (vidTestRoutines, vidSetRoutines).
 *
 * As in the asm: the CGA is there when register 0Fh of the 6845 at 3D4h
 * keeps a value written to it (the other devices are taken as there);
 * the mode is BIOS mode 6, the colored devices set the foreground of
 * the BIOS palette (int 10h, 0Bh, bh 0) to their number, the inverse
 * device draws black as 1s; the screen goes off and on through the mode
 * control register (3D8h).  The BIOS calls go through ghal_dos_int, the
 * ports through ghal_io.
 *
 * Not taken over: the splash screen check (VS_IGNORE_SPLASH_MODE,
 * SGIT_CURRENT_SIMPLE_GRAPHICS_MODE: the loader of the C kernel shows
 * none, so the mode is always set).  The asm's VidSetInverseCGA patched
 * SetResetColor for good, so a normal device set after the inverse one
 * kept part of it; here each device set takes its own (DS_inverse).
 */
#include "cga.h"

/* cgaConstant.def */
#define GR02_6420		6	/* 640x200 2 colors */
#define SET_PALETTE		0x0b
#define CGA_MODE_CONTROL	0x3d8
#define CGA_ENABLE_VIDEO	0x1e
#define CGA_DISABLE_VIDEO	0x16
#define CRTC_INDEX		0x3d4

/* VidTestCGA: the 6845's cursor low register keeps what is written */
static word VidTestCGA(void)
{
    byte old, now;
    volatile int i;

    ghal_io_out8(CRTC_INDEX, 0x0f);
    old = ghal_io_in8(CRTC_INDEX + 1);
    ghal_io_out8(CRTC_INDEX + 1, 0x66);
    for (i = 0; i < 0x100; i++)
	;
    now = ghal_io_in8(CRTC_INDEX + 1);
    ghal_io_out8(CRTC_INDEX + 1, old);
    return now == 0x66 ? DP_PRESENT : DP_NOT_PRESENT;
}

word VidDevTest(const char *name)
{
    word d = DumbEnumerate(cgaDeviceNames, cgaNumDevices, name);

    if (d == 0xffff)
	return DP_INVALID_DEVICE;
    return d == VD_CGA ? VidTestCGA() : DP_PRESENT;	/* Compat */
}

Boolean VidDevSet(const char *name)
{
    static word curDevice = 0xffff;
    DumbScreen s = { 640, 200, 80, 0xb8000UL, 2, 0x2000, FALSE, FALSE };
    ghal_dos_regs r;
    word d = DumbEnumerate(cgaDeviceNames, cgaNumDevices, name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    DumbSetVMode(GR02_6420);		/* VidSetCGA */
    if (d > VD_CGA && d <= VD_CGA_BW) {	/* VidSetColorCGA */
	memset(&r, 0, sizeof(r));
	r.eax = SET_PALETTE << 8;
	r.ebx = d;			/* bh 0: the foreground */
	DumbBios(&r);
    }
    s.DS_inverse = d == VD_CGA_INVERSE;	/* VidSetInverseCGA */
    if (DumbStart(&s))
	return TRUE;
    curDevice = d;
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted, through the mode control */
void VidDevScreen(Boolean on)
{
    if (DumbScreenCount(on))
	ghal_io_out8(CGA_MODE_CONTROL,
		     on ? CGA_ENABLE_VIDEO : CGA_DISABLE_VIDEO);
}
