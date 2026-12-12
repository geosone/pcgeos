/*
 * egaAdmin.c -- after egaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestEGA, VidTestEGACompat, VidSetEGA) and egaTables.asm
 * (vidTestRoutines, vidSetRoutines); with the parts of vidcomInfo.asm
 * the device part keeps (the video mode before GEOS, VidExit giving it
 * back).
 *
 * As in the asm: the EGA is there when the BIOS's EGA information (int
 * 10h, 12h with bl 10h) answers and has 256K (bl 3); the compatible
 * device is always there.  The mode is BIOS mode 10h.  The screen is
 * switched off by setting all 16 palette registers and the overscan to
 * 0, and on again with the palette of egaPalette.asm (palCurEntries),
 * both through the BIOS (int 10h, 1002h, es:dx at a DOS buffer).
 *
 * Not taken over: the splash screen check (as vgaAdmin.c).  The EGA
 * palette of egaPalette.asm (SetDevicePalette, FixColorRGB) changes no
 * register in the asm either: a palette set is the vidcom's alone.
 */
#include "ega.h"

/* vidcomConstant.def */
#define VIDEO_BIOS		0x10
#define SET_VMODE		0x00
#define GET_VMODE		0x0f
#define GR0F_6435		0x10	/* 640x350 16 colors */
#define SET_PALREGS		0x1002
#define GET_CONFIG		0x12

static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

/* egaPalette.asm palCurEntries, and the overscan register */
static const byte palCurEntries[17] = {
    0, 1, 2, 3, 4, 5, 0x14, 7, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e,
    0x3f, 0
};

static void Bios(ghal_dos_regs *r)
{
    ghal_dos_int(VIDEO_BIOS, r);
}

/* VidTestEGA: the EGA information of the BIOS */
static word VidTestEGA(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = GET_CONFIG << 8;
    r.ebx = 0x10;			/* return EGA information */
    Bios(&r);
    if ((byte) r.ebx == 0x10)		/* unchanged: no EGA */
	return DP_NOT_PRESENT;
    return (byte) r.ebx == 3 ? DP_PRESENT : DP_NOT_PRESENT;
}

/* vidTestRoutines */
static word VidTestDev(word d)
{
    return d == 0 ? VidTestEGA() : DP_PRESENT;	/* VidTestEGACompat */
}

/* SET_PALREGS with the 17 bytes given */
static void SetPalRegs(const byte *pal)
{
    ghal_dos_mem buf;
    ghal_dos_regs r;

    if (ghal_dos_mem_alloc(17, 0, &buf) != GHAL_OK)
	return;
    memcpy(buf.ptr, pal, 17);
    memset(&r, 0, sizeof(r));
    r.eax = SET_PALREGS;
    r.es = buf.segment;
    r.edx = 0;
    Bios(&r);
    ghal_dos_mem_free(&buf);
}

/* EnumerateDevice: the passed name against the start of each name */
static word VidEnumerateDevice(const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    for (i = 0; i < egaNumDevices; i++) {
	for (a = name, b = egaDeviceNames[i]; *a && *a == *b; a++, b++)
	    ;
	if (!*a)
	    return i;
    }
    return 0xffff;
}

/* the video mode before GEOS (vidcomInfo.asm VidInit asked the loader;
 * the C kernel does not know it, so the BIOS is asked) */
Boolean VidDevInit(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = GET_VMODE << 8;
    if (ghal_dos_int(VIDEO_BIOS, &r) == GHAL_OK)
	prevVideoMode = (byte) (r.eax & 0x7f);
    return FALSE;
}

VideoDriverInfo *VidDevInfo(DriverRegs *r)
{
    (void) r;
    return &DriverTable;
}

void VidDevBegin(DriverRegs *r)
{
    (void) r;
}

/* the drawing goes straight to the planes */
void VidDevUpdate(void)
{
}

/* GEOS ends without DR_EXIT (a fatal error, a fault): the video mode
 * before GEOS back (as vga16Admin.c) */
static void VidRestoreAtEnd(void *ctx)
{
    ghal_dos_regs r;

    (void) ctx;
    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | prevVideoMode;
    Bios(&r);
}

void VidDevExit(void)
{
    ghal_dos_regs r;

    if (curDevice != 0xffff) {
	ghal_cleanup_remove(VidRestoreAtEnd, NULL);
	VgaClose();
	memset(&r, 0, sizeof(r));
	r.eax = (SET_VMODE << 8) | prevVideoMode;
	Bios(&r);
	curDevice = 0xffff;
    }
}

word VidDevTest(const char *name)
{
    word d = VidEnumerateDevice(name);

    if (d == 0xffff)
	return DP_INVALID_DEVICE;
    return VidTestDev(d);
}

/* VidSetEGA (both devices) */
Boolean VidDevSet(const char *name)
{
    ghal_dos_regs r;
    word d = VidEnumerateDevice(name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    if (VidTestDev(d) != DP_PRESENT)
	return TRUE;
    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | GR0F_6435;
    Bios(&r);
    if (VgaOpen(640, 350))
	return TRUE;
    VgaPtrReset();
    curDevice = d;
    (void) ghal_cleanup_add(VidRestoreAtEnd, NULL);
    videoEnabled = 1;			/* video is ON */
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted; off is a black palette */
void VidDevScreen(Boolean on)
{
    static const byte black[17];

    if (on) {
	if (++videoEnabled > 1)
	    return;
	videoEnabled = 1;
	SetPalRegs(palCurEntries);
    } else {
	if (--videoEnabled < 0) {
	    videoEnabled = 0;
	    return;
	}
	if (videoEnabled)
	    return;
	SetPalRegs(black);
    }
}
