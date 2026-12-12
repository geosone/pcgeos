/*
 * hgcAdmin.c -- after hgcAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestHGC, VidTestHGCCompat, VidSetHGC, VidSetInverseHGC) and the
 * routine tables of hgcTables.asm.
 *
 * As in the asm: the Hercules card is there when register 0Fh of the
 * 6845 at 3B4h keeps a value written to it and the vertical sync bit of
 * the status port (3BAh) changes (the compatible device is taken as
 * there).  VidSetHGC tells the BIOS data area of the graphics mode,
 * allows graphics and 64K (3BFh), programs the 6845 for 720x348 and
 * switches the mode control (3B8h) to graphics with video on, then
 * clears the 32K of the screen; the inverse device draws black as 1s.
 * The screen goes off and on through the mode control.  The ports go
 * through ghal_io, the BIOS data area through ghal_dos_ptr.
 *
 * Not taken over: the splash screen check (VS_IGNORE_SPLASH_MODE,
 * SGIT_CURRENT_SIMPLE_GRAPHICS_MODE: the loader of the C kernel shows
 * none, so the mode is always set).  The asm's VidSetInverseHGC patched
 * SetResetColor for good; here each device set takes its own
 * (DS_inverse).
 */
#include "hgc.h"

/* hgcConstant.def */
#define CRTC_ADDRESS		0x3b4
#define HGC_STATUS		0x3ba
#define HGC_MODE		0x3b8
#define MODE_720_348		0x02
#define MODE_VIDEO_ON		0x08
#define HGC_ENABLE_VIDEO	(MODE_720_348 | MODE_VIDEO_ON)
#define HGC_DISABLE_VIDEO	MODE_720_348
#define HGC_CONFIG		0x3bf
#define CONFIG_ALLOW_GR		0x01
#define CONFIG_ENABLE_64K	0x02
#define BIOS_DATA		0x449	/* 40:49h */
#define SCREEN_BUFFER		0xb0000UL

/* VidTestHGC: the 6845, then the vertical sync changing */
static word VidTestHGC(void)
{
    byte old, now, sync;
    volatile int i;
    unsigned n;
    uint64_t start;

    ghal_io_out8(CRTC_ADDRESS, 0x0f);
    old = ghal_io_in8(CRTC_ADDRESS + 1);
    ghal_io_out8(CRTC_ADDRESS + 1, 0x66);
    for (i = 0; i < 0x100; i++)
	;
    now = ghal_io_in8(CRTC_ADDRESS + 1);
    ghal_io_out8(CRTC_ADDRESS + 1, old);
    if (now != 0x66)
	return DP_NOT_PRESENT;
    sync = (byte) (ghal_io_in8(HGC_STATUS) & 0x80);
    /* the asm read the status 8000h times, longer than a frame on the
     * PCs of its day; under DPMI or in an emulator the reads can be
     * much faster, so the wait is at least those reads and 100 ms (five
     * frames at 50 Hz) */
    start = ghal_time_monotonic_ns();
    for (n = 0; n < 0x8000 ||
		ghal_time_monotonic_ns() - start < 100000000ULL; n++)
	if ((byte) (ghal_io_in8(HGC_STATUS) & 0x80) != sync)
	    return DP_PRESENT;
    return DP_NOT_PRESENT;
}

word VidDevTest(const char *name)
{
    word d = DumbEnumerate(hgcDeviceNames, hgcNumDevices, name);

    if (d == 0xffff)
	return DP_INVALID_DEVICE;
    return d == VD_HERCULES_HGC_COMPAT ? DP_PRESENT : VidTestHGC();
}

/* VidSetHGC */
static Boolean SetHGC(void)
{
    byte *bios = ghal_dos_ptr(BIOS_DATA);
    void *p;
    word i;

    if (!bios)
	return TRUE;
    memcpy(bios, hgcBIOSData, BIOS_DATA_LENGTH);
    ghal_io_out8(HGC_CONFIG, CONFIG_ALLOW_GR | CONFIG_ENABLE_64K);
    ghal_io_out8(HGC_MODE, 0);
    for (i = 0; i < CRTC_PARAMS_LENGTH; i++) {
	ghal_io_out8(CRTC_ADDRESS, (byte) i);
	ghal_io_out8(CRTC_ADDRESS + 1, hgcCRTCParams[i]);
    }
    ghal_io_out8(HGC_MODE, HGC_ENABLE_VIDEO);
    if (ghal_phys_map(SCREEN_BUFFER, 0x8000, &p) != GHAL_OK)
	return TRUE;
    memset(p, 0, 0x8000);
    ghal_phys_unmap(p, 0x8000);
    return FALSE;
}

Boolean VidDevSet(const char *name)
{
    static word curDevice = 0xffff;
    DumbScreen s = { 720, 348, 90, SCREEN_BUFFER, 4, 0x2000, FALSE, FALSE };
    word d = DumbEnumerate(hgcDeviceNames, hgcNumDevices, name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    if (SetHGC())
	return TRUE;
    s.DS_inverse = d == VD_HERCULES_HGC_INVERSE;
    if (DumbStart(&s))
	return TRUE;
    curDevice = d;
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted, through the mode control */
void VidDevScreen(Boolean on)
{
    if (DumbScreenCount(on))
	ghal_io_out8(HGC_MODE, on ? HGC_ENABLE_VIDEO : HGC_DISABLE_VIDEO);
}
