/*
 * vgaAdmin.c -- after vgaAdmin.asm (VidScreenOff, VidScreenOn,
 * VidTestVGA, VidSetVGA and the palettes of the devices) and
 * vgaTables.asm (vidTestRoutines, vidSetRoutines); with the parts of
 * vidcomInfo.asm the device part keeps (the video mode before GEOS,
 * VidExit giving it back).
 *
 * As in the asm: the VGA is there when the BIOS's display combination
 * (int 10h, 1A00h) is a VGA (7 or 8); the mode is BIOS mode 12h, and
 * the grey and II devices change the 16 DAC registers the palette
 * registers point to.  The BIOS calls go through ghal_dos_int.
 *
 * Not taken over: the splash screen check (VS_IGNORE_SPLASH_MODE,
 * SGIT_CURRENT_SIMPLE_GRAPHICS_MODE: the loader of the C kernel shows
 * none, so the mode is always set).
 */
#include "vga.h"

/* vgaConstant.def / vidcomConstant.def */
#define VIDEO_BIOS		0x10
#define SET_VMODE		0x00
#define GET_VMODE		0x0f
#define GR0F_6448		0x12	/* 640x480 16 colors */
#define GET_PALREG		0x1007
#define SET_DACREG		0x1010
#define ALT_SELECT		0x12
#define VIDEO_SCREEN_ON_OFF	0x36
#define VGA_ENABLE_VIDEO	0
#define VGA_DISABLE_VIDEO	1

static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

/* the palettes of vgaAdmin.asm, DAC values of 0 to 63 */
static const byte Palette16[16 * 3] = {
    0, 0, 0,  5, 5, 5,  8, 8, 8,  11, 11, 11,
    14, 14, 14,  17, 17, 17,  20, 20, 20,  24, 24, 24,
    28, 28, 28,  32, 32, 32,  36, 36, 36,  40, 40, 40,
    45, 45, 45,  50, 50, 50,  56, 56, 56,  63, 63, 63
};
static const byte Palette8[16 * 3] = {
    0, 0, 0,  14, 14, 14,  22, 22, 22,  29, 29, 29,
    36, 36, 36,  45, 45, 45,  54, 54, 54,  63, 63, 63,
    0, 0, 0,  14, 14, 14,  22, 22, 22,  29, 29, 29,
    36, 36, 36,  45, 45, 45,  54, 54, 54,  63, 63, 63
};
static const byte Palette4[16 * 3] = {
    0, 0, 0,  21, 21, 21,  21, 21, 21,  21, 21, 21,
    21, 21, 21,  21, 21, 21,  21, 21, 21,  42, 42, 42,
    21, 21, 21,  42, 42, 42,  42, 42, 42,  42, 42, 42,
    42, 42, 42,  42, 42, 42,  42, 42, 42,  63, 63, 63
};
static const byte PaletteVGAII[16 * 3] = {
    0, 0, 0,  0, 0, 42,  0, 42, 0,  0, 42, 42,
    42, 0, 0,  42, 0, 42,  42, 21, 0,  48, 48, 48,
    32, 32, 32,  21, 21, 63,  21, 63, 21,  21, 63, 63,
    63, 21, 21,  63, 21, 63,  63, 63, 21,  63, 63, 63
};
static const byte defVGAPalette[16 * 3] = {
    0x00, 0x00, 0x00,  0x00, 0x00, 0x2a,  0x00, 0x2a, 0x00,
    0x00, 0x2a, 0x2a,  0x2a, 0x00, 0x00,  0x2a, 0x00, 0x2a,
    0x2a, 0x15, 0x00,  0x2a, 0x2a, 0x2a,  0x15, 0x15, 0x15,
    0x15, 0x15, 0x3f,  0x15, 0x3f, 0x15,  0x15, 0x3f, 0x3f,
    0x3f, 0x15, 0x15,  0x3f, 0x15, 0x3f,  0x3f, 0x3f, 0x15,
    0x3f, 0x3f, 0x3f
};

/* vidSetRoutines: the palette of each device */
static const byte *const devPalette[] = {
    defVGAPalette, Palette16, Palette8, Palette4, PaletteVGAII
};

static void Bios(ghal_dos_regs *r)
{
    ghal_dos_int(VIDEO_BIOS, r);
}

/* VidTestVGA: the display combination code */
static word VidTestVGA(void)
{
    ghal_dos_regs r;
    byte bl;

    memset(&r, 0, sizeof(r));
    r.eax = 0x1a00;
    Bios(&r);
    if ((byte) r.eax != 0x1a)
	return DP_NOT_PRESENT;
    bl = (byte) r.ebx;
    return bl >= 7 && bl <= 8 ? DP_PRESENT : DP_NOT_PRESENT;
}

/* SetPalette: the DAC register each of the 16 palette registers names */
static void SetPalette(const byte *pal)
{
    ghal_dos_regs r;
    dword dac;
    word i;

    for (i = 0; i < 16; i++, pal += 3) {
	memset(&r, 0, sizeof(r));
	r.eax = GET_PALREG;
	r.ebx = i;
	Bios(&r);
	dac = (r.ebx >> 8) & 0xff;		/* bh: the color code */
	memset(&r, 0, sizeof(r));
	r.eax = SET_DACREG;
	r.ebx = dac;
	r.edx = (dword) pal[0] << 8;		/* dh red */
	r.ecx = (dword) pal[1] << 8 | pal[2];	/* ch green, cl blue */
	Bios(&r);
    }
}

/* EnumerateDevice: the passed name against the start of each name */
static word VidEnumerateDevice(const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    for (i = 0; i < vgaNumDevices; i++) {
	for (a = name, b = vgaDeviceNames[i]; *a && *a == *b; a++, b++)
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
    return VidTestVGA();
}

/* VidSetVGA and the device's palette */
Boolean VidDevSet(const char *name)
{
    ghal_dos_regs r;
    word d = VidEnumerateDevice(name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    if (VidTestVGA() != DP_PRESENT)
	return TRUE;
    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | GR0F_6448;
    Bios(&r);
    SetPalette(devPalette[d]);
    if (VgaOpen(640, 480))
	return TRUE;
    VgaPtrReset();
    curDevice = d;
    (void) ghal_cleanup_add(VidRestoreAtEnd, NULL);
    videoEnabled = 1;			/* video is ON */
    return FALSE;
}

/* VidScreenOff / VidScreenOn: counted, through the BIOS */
void VidDevScreen(Boolean on)
{
    ghal_dos_regs r;

    if (on) {
	if (++videoEnabled > 1)
	    return;
	videoEnabled = 1;
    } else {
	if (--videoEnabled < 0) {
	    videoEnabled = 0;
	    return;
	}
	if (videoEnabled)
	    return;
    }
    memset(&r, 0, sizeof(r));
    r.eax = (ALT_SELECT << 8) | (on ? VGA_ENABLE_VIDEO : VGA_DISABLE_VIDEO);
    r.ebx = VIDEO_SCREEN_ON_OFF;
    Bios(&r);
}
