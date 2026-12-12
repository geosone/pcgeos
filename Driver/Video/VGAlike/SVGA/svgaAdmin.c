/*
 * svgaAdmin.c -- after svgaAdmin.asm (VidScreenOff, VidScreenOn, the
 * device tests VidTestVESA ... VidTestLaser, the mode sets
 * VidSetWithOldBIOS, VidSetEverex, VidSetHeadland, VidSetLaser,
 * CompareStringIgnoreCase) and svgaTables.asm (vidTestRoutines,
 * vidSetRoutines); with the parts of vidcomInfo.asm the device part
 * keeps (the video mode before GEOS, VidExit giving it back).
 *
 * As in the asm: each device has its test, mostly a signature in the
 * board's BIOS at C000h or a register that answers, and its mode set,
 * mostly the old BIOS mode number of the board (OldBIOSModeNums) with
 * the 16 DAC registers of the default palette.  The BIOS calls go
 * through ghal_dos_int, the ports through ghal_io, the BIOS ROM and the
 * BIOS data area are read through ghal_dos_ptr; the CHiPS test's cli/sti
 * is ghal_crit.
 *
 * Not taken over: the splash screen check (VS_IGNORE_SPLASH_MODE,
 * SGIT_CURRENT_SIMPLE_GRAPHICS_MODE: the loader of the C kernel shows
 * none, so the mode is always set).
 */
#include "svga.h"

#define VIDEO_BIOS		0x10
#define SET_VMODE		0x00
#define GET_VMODE		0x0f
#define SET_DACREGS		0x1012
#define ALT_SELECT		0x12
#define VIDEO_SCREEN_ON_OFF	0x36
#define VGA_ENABLE_VIDEO	0
#define VGA_DISABLE_VIDEO	1
#define VESA_BIOS_EXT		0x4f
#define VESA_GET_SVGA_INFO	0x00
#define VESA_800x600_4BIT	0x102
#define HEADLAND_INQUIRE	0x6f00
#define HEADLAND_SET_MODE	0x6f05
#define HEADLAND_GET_CONFIG	0x6f07
#define HEADLAND_800_MODE	0x62
#define EVEREX_SET_MODE		0x70
#define EVEREX_800_MODE		0x02

#define VD_EVEREX_VP800		1
#define VD_HEADLAND_800		2
#define VD_LASER_800		18

static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

static void Bios(ghal_dos_regs *r)
{
    ghal_dos_int(VIDEO_BIOS, r);
}

/* the video BIOS ROM at C000h:off */
static const byte *Rom(word off)
{
    return ghal_dos_ptr(0xc0000UL + off);
}

static word RomWord(word off)
{
    const byte *p = Rom(off);

    return p ? (word) (p[0] | p[1] << 8) : 0;
}

/* the ROM at off against s (repe cmpsb) */
static Boolean RomIs(word off, const char *s, word n)
{
    const byte *p = Rom(off);

    return p && !memcmp(p, s, n);
}

/* VidTestVESA: the VESA BIOS lists mode 102h; "can't tell" if not */
static word VidTestVESA(void)
{
    ghal_dos_mem m;
    ghal_dos_regs r;
    const byte *b;
    const word *list;
    word i, res = DP_CANT_TELL;

    if (ghal_dos_mem_alloc(512, 0, &m) != GHAL_OK)
	return DP_CANT_TELL;
    memset(m.ptr, 0, 512);
    memset(&r, 0, sizeof(r));
    r.eax = (VESA_BIOS_EXT << 8) | VESA_GET_SVGA_INFO;
    r.es = m.segment;
    Bios(&r);
    b = m.ptr;
    if ((word) r.eax == VESA_BIOS_EXT && !memcmp(b, "VESA", 4)) {
	list = ghal_dos_ptr((dword) (b[0x10] | b[0x11] << 8) * 16 +
			    (word) (b[0x0e] | b[0x0f] << 8));
	for (i = 0; list && i < 256 && list[i] != 0xffff; i++)
	    if (list[i] == VESA_800x600_4BIT) {
		res = DP_PRESENT;
		break;
	    }
    }
    ghal_dos_mem_free(&m);
    return res;
}

/* VidTestEverex: the BIOS's get-info call, else the board's number
 * after "EV" in its BIOS */
static word VidTestEverex(void)
{
    static const char sig[] = "EVEREX SYSTEM INC.";
    const word evlen = sizeof(sig) - 1;
    ghal_dos_regs r;
    const byte *p;
    word di, ax;

    memset(&r, 0, sizeof(r));
    r.eax = 0x7000;
    Bios(&r);
    if ((byte) r.eax == 0x70 && (byte) r.ecx >= 6)
	return DP_PRESENT;
    p = Rom(0);
    if (!p)
	return DP_NOT_PRESENT;
    /* repne scasb for 'E' over 1000h bytes, then 'V' after it */
    for (di = 0; di < 0x1000; di++) {
	if (p[di] != 'E')
	    continue;
	if (di + 1 >= 0x1000)
	    break;			/* jcxz notFound */
	if (p[di + 1] != 'V')
	    continue;
	ax = (word) (p[di + evlen] | p[di + evlen + 1] << 8);
	if (ax == 0x5703 || ax == 0x572b || ax == 0x5902 || ax == 0x5926)
	    return DP_PRESENT;
	return DP_NOT_PRESENT;
    }
    return DP_NOT_PRESENT;
}

/* VidTestHeadland: the Video 7 BIOS answers "V7" (or "HT") and a chip
 * of version 70h to 7Fh */
static word VidTestHeadland(void)
{
    ghal_dos_regs r;
    word bx;
    byte bh;

    memset(&r, 0, sizeof(r));
    r.eax = HEADLAND_INQUIRE;
    Bios(&r);
    bx = (word) r.ebx;
    /* '7V', 'TH': Esp's character words are in memory order */
    if (bx != 0x5637 && bx != 0x4854)
	return DP_NOT_PRESENT;
    memset(&r, 0, sizeof(r));
    r.eax = HEADLAND_GET_CONFIG;
    Bios(&r);
    bh = (byte) (r.ebx >> 8);
    return bh >= 0x70 && bh <= 0x7f ? DP_PRESENT : DP_NOT_PRESENT;
}

/* CompareStringIgnoreCase */
static Boolean SameIgnoreCase(const byte *a, const char *b, word n)
{
    byte c;

    for (; n; n--, a++, b++) {
	c = *a;
	if (c >= 'a' && c <= 'z')
	    c = (byte) (c - 'a' + 'A');
	if (c == (byte) *b)
	    continue;
	if (c >= 'A' && c <= 'Z')
	    c = (byte) (c - 'A' + 'a');
	if (c != (byte) *b)
	    return FALSE;
    }
    return TRUE;
}

/* VidTestOak: "OAK" in the first 100 bytes of the BIOS */
static word VidTestOak(void)
{
    const byte *p = Rom(0);
    word i;

    if (!p)
	return DP_NOT_PRESENT;
    for (i = 0; i < 100; i++)
	if (SameIgnoreCase(p + i, "OAK", 3))
	    return DP_PRESENT;
    return DP_NOT_PRESENT;
}

static word VidTestAhead(void)
{
    return RomIs(0x25, "AHEAD", 5) ? DP_PRESENT : DP_NOT_PRESENT;
}

static word VidTestATI(void)
{
    return RomIs(0x31, "761295520", 9) ? DP_PRESENT : DP_NOT_PRESENT;
}

/* VidTestCirrus: "CL" in the BIOS, else the extension register of the
 * sequencer unlocks with the CRTC's ID as the password */
static word VidTestCirrus(void)
{
    const byte *bda = ghal_dos_ptr(0x463);
    word crtc, restore;
    byte pass, v;
    word res = DP_NOT_PRESENT;

    if (RomIs(6, "LC", 2))		/* 'LC' (Esp: in memory order) */
	return DP_PRESENT;
    if (!bda)
	return DP_NOT_PRESENT;
    crtc = (word) (bda[0] | bda[1] << 8);
    ghal_io_out8(crtc, 0x0c);		/* start address register */
    restore = (word) (ghal_io_in8((uint16_t) (crtc + 1)) << 8 | 0x0c);
    ghal_io_out8((uint16_t) (crtc + 1), 0);
    ghal_io_out8(crtc, 0x1f);		/* the ID register */
    pass = ghal_io_in8((uint16_t) (crtc + 1));
    ghal_io_out8(GR_SEQUENCER, 0x06);	/* extension control */
    ghal_io_out8(GR_SEQUENCER + 1, pass);
    v = ghal_io_in8(GR_SEQUENCER + 1);
    if (v == 1) {
	ghal_io_out8(GR_SEQUENCER + 1, (byte) (pass >> 4 | pass << 4));
	if (!ghal_io_in8(GR_SEQUENCER + 1))
	    res = DP_PRESENT;
    }
    ghal_io_out16(crtc, restore);
    return res;
}

/* VidTestCHiPS: the global ID 5Ah in setup mode, an 82C452 */
static word VidTestCHiPS(void)
{
    byte id, ver;

    ghal_crit_enter();			/* cli */
    ghal_io_out8(0x46e8, (byte) (ghal_io_in8(0x46e8) | 0x10));
    ghal_io_out8(0x103, (byte) (ghal_io_in8(0x103) | 0x80));
    id = ghal_io_in8(0x104);
    ghal_io_out8(0x46e8, (byte) (ghal_io_in8(0x46e8) & 0xef));
    ghal_crit_leave();			/* sti */
    ghal_io_out8(0x3d6, 0);
    ver = ghal_io_in8(0x3d7);
    return id == 0x5a && ver == 0x10 ? DP_PRESENT : DP_NOT_PRESENT;
}

/* VidTestGenoa: 77 11 99 66 where the BIOS's word at 37h points */
static word VidTestGenoa(void)
{
    static const char sig[4] = { 0x77, 0x11, (char) 0x99, 0x66 };

    return RomIs(RomWord(0x37), sig, 4) ? DP_PRESENT : DP_NOT_PRESENT;
}

/* VidTestTrident: chip version 1 to 4 in the sequencer's register 0Bh */
static word VidTestTrident(void)
{
    byte v;

    ghal_io_out8(0x3c4, 0x0b);
    v = (byte) (ghal_io_in8(0x3c5) & 0x0f);
    return v && v <= 4 ? DP_PRESENT : DP_NOT_PRESENT;
}

/* VidTestTseng: the page select register keeps what is written */
static word VidTestTseng(void)
{
    byte old = ghal_io_in8(0x3cd);
    word res = DP_NOT_PRESENT;

    ghal_io_out8(0x3cd, (byte) ((old & 0xc0) | 0x55));
    if (ghal_io_in8(0x3cd) == 0x55) {
	ghal_io_out8(0x3cd, 0xaa);
	if (ghal_io_in8(0x3cd) == 0xaa)
	    res = DP_PRESENT;
    }
    ghal_io_out8(0x3cd, old);
    return res;
}

/* VidTestParadise: "VGA=" at 7Dh */
static word VidTestParadise(void)
{
    return RomIs(0x7d, "VGA=", 4) ? DP_PRESENT : DP_NOT_PRESENT;
}

/* VidTestLaser: no way to tell */
static word VidTestLaser(void)
{
    return DP_CANT_TELL;
}

typedef word (*SvgaTest)(void);

/* vidTestRoutines */
static const SvgaTest vidTestRoutines[] = {
    VidTestVESA, VidTestEverex, VidTestHeadland, VidTestOak, VidTestAhead,
    VidTestATI, VidTestCirrus, VidTestCHiPS, VidTestGenoa, VidTestTrident,
    VidTestTseng, VidTestParadise, VidTestTrident, VidTestTseng,
    VidTestTseng, VidTestTseng, VidTestTseng, VidTestCirrus, VidTestLaser
};

/* the 16 DAC registers (6 bits) */
static const byte defVGAPalette[16 * 3] = {
    0x00, 0x00, 0x00,  0x00, 0x00, 0x2a,  0x00, 0x2a, 0x00,
    0x00, 0x2a, 0x2a,  0x2a, 0x00, 0x00,  0x2a, 0x00, 0x2a,
    0x2a, 0x15, 0x00,  0x2a, 0x2a, 0x2a,  0x15, 0x15, 0x15,
    0x15, 0x15, 0x3f,  0x15, 0x3f, 0x15,  0x15, 0x3f, 0x3f,
    0x3f, 0x15, 0x15,  0x3f, 0x15, 0x3f,  0x3f, 0x3f, 0x15,
    0x3f, 0x3f, 0x3f
};

/* the boards' BIOS modes of 800x600 16 colors */
static const byte OldBIOSModeNums[] = {
    0x6a, 0x02, 0x05, 0x52, 0x6a, 0x54, 0x6a, 0x6a, 0x79, 0x5b, 0x29,
    0x58, 0x6a, 0x29, 0x29, 0x29, 0x29, 0x64
};

/* VidSetWithOldBIOS: the mode, then the first 16 DAC registers */
static void VidSetWithOldBIOS(word device)
{
    ghal_dos_mem m;
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | OldBIOSModeNums[device];
    Bios(&r);
    if (ghal_dos_mem_alloc(sizeof(defVGAPalette), 0, &m) != GHAL_OK)
	return;
    memcpy(m.ptr, defVGAPalette, sizeof(defVGAPalette));
    memset(&r, 0, sizeof(r));
    r.eax = SET_DACREGS;
    r.ebx = 0;
    r.ecx = 16;
    r.es = m.segment;
    r.edx = 0;
    Bios(&r);
    ghal_dos_mem_free(&m);
}

static void VidSetEverex(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = (SET_VMODE << 8) | EVEREX_SET_MODE;
    r.ebx = EVEREX_800_MODE;
    Bios(&r);
}

static void VidSetHeadland(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = HEADLAND_SET_MODE;
    r.ebx = HEADLAND_800_MODE;
    Bios(&r);
}

/* VidSetLaser: mode 12h, then Laser's sequencer and CRTC values */
static void VidSetLaser(void)
{
    static const byte seqTable[] = {
	0, 0x00,  1, 0x01,  2, 0x0f,  3, 0x00,  4, 0x06,  0, 0x03
    };
    static const byte crtcTable[] = {
	0x11, 0x2c,  0x00, 0x7a,  0x01, 0x63,  0x02, 0x63,  0x03, 0x19,
	0x04, 0x69,  0x05, 0x99,  0x06, 0x68,  0x07, 0xe0,  0x08, 0x00,
	0x09, 0x60,  0x0a, 0x00,  0x0b, 0x00,  0x0c, 0x00,  0x0d, 0x00,
	0x0e, 0x00,  0x0f, 0x00,  0x10, 0x59,  0x12, 0x57,  0x13, 0x32,
	0x14, 0x00,  0x15, 0x57,  0x16, 0x60,  0x17, 0xe3,  0x18, 0xff
    };
    ghal_dos_regs r;
    word i;

    memset(&r, 0, sizeof(r));
    r.eax = 0x12;
    Bios(&r);
    ghal_io_out8(0x3c2, 0xeb);
    for (i = 0; i < sizeof(seqTable); i += 2) {
	ghal_io_out8(0x3c4, seqTable[i]);
	ghal_io_out8(0x3c5, seqTable[i + 1]);
    }
    for (i = 0; i < sizeof(crtcTable); i += 2) {
	ghal_io_out8(0x3d4, crtcTable[i]);
	ghal_io_out8(0x3d5, crtcTable[i + 1]);
    }
    (void) ghal_io_in8(0x3ba);
    (void) ghal_io_in8(0x3da);
    ghal_io_out8(0x3c0, 0x11);
    ghal_io_out8(0x3c0, 0);
    ghal_io_out8(0x3c0, 0x20);
    (void) ghal_io_in8(0x3ba);
    (void) ghal_io_in8(0x3da);
    ghal_io_out8(0x3c0, 0x13);
    ghal_io_out8(0x3c0, 0);
    ghal_io_out8(0x3c0, 0x20);
}

/* vidSetRoutines */
static void VidSetMode(word device)
{
    switch (device) {
    case VD_EVEREX_VP800:
	VidSetEverex();
	break;
    case VD_HEADLAND_800:
	VidSetHeadland();
	break;
    case VD_LASER_800:
	VidSetLaser();
	break;
    default:
	VidSetWithOldBIOS(device);
	break;
    }
}

/* EnumerateDevice: the passed name against the start of each name */
static word VidEnumerateDevice(const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    for (i = 0; i < svgaNumDevices; i++) {
	for (a = name, b = svgaDeviceNames[i]; *a && *a == *b; a++, b++)
	    ;
	if (!*a)
	    return i;
    }
    return 0xffff;
}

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

void VidDevUpdate(void)
{
}

/* GEOS ends without DR_EXIT: the video mode before GEOS back (as
 * vga16Admin.c) */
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
    if (curDevice != 0xffff) {
	ghal_cleanup_remove(VidRestoreAtEnd, NULL);
	VgaClose();
	VidRestoreAtEnd(NULL);
	curDevice = 0xffff;
    }
}

word VidDevTest(const char *name)
{
    word d = VidEnumerateDevice(name);

    if (d == 0xffff)
	return DP_INVALID_DEVICE;
    return vidTestRoutines[d]();
}

Boolean VidDevSet(const char *name)
{
    word d = VidEnumerateDevice(name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    VidSetMode(d);
    if (VgaOpen(800, 600))
	return TRUE;
    VgaPtrReset();
    curDevice = d;
    (void) ghal_cleanup_add(VidRestoreAtEnd, NULL);
    videoEnabled = 1;
    return FALSE;
}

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
