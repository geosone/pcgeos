/*
 * vga8Admin.c -- after vga8Admin.asm: the device tests and the mode set
 * of the VESA 256-color driver (VidTestVESA, VidSetVESA) and
 * VidScreenOff/On; with the parts of vidcomInfo.asm the device part
 * keeps (the video mode before GEOS, VidExit giving it back).
 *
 * As in the asm: a device is present when the VESA BIOS lists its mode
 * (101h, 103h, 105h, 107h) and the mode is supported; the size,
 * resolution and display type come from the asm's tables by the mode
 * number, the bytes a scan line from the BIOS, and the DAC starts as
 * the default palette.  As vga16.geo, dos32 sets the mode with its
 * linear frame buffer when the BIOS has one (VBE 2.0; "vesaLinear =
 * false" in [screen0] takes the window); else the window, which must
 * read and write (the asm also took a write and a read window apart).
 * The BIOS calls go through ghal_dos_int with a DOS buffer of the
 * driver's own.
 */
#include "vga8.h"
#include <initfile.h>

byte *vgaFb;
dword vgaFbSize;
word vgaScan;
sword vgaW, vgaH;
Boolean vgaOpen;

static ghal_dos_mem vesaBuf;
static dword vesaLfb;
static word vesaScan;
static byte vesaWinNum;
static word vesaWinSeg;
static dword vesaWinGran, vesaWinSize;
static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

#define VIDEO_BIOS		0x10
#define VESA_BIOS_EXT		0x4f
#define VESA_GET_SVGA_INFO	0x00
#define VESA_GET_MODE_INFO	0x01
#define VESA_SET_MODE		0x02
#define VESA_MODE_NONE		0xffff
#define VESA_LINEAR		0x4000
#define VMA_SUPPORTED		0x0001
#define VMA_LINEAR		0x0080
#define VWA_RW			0x07
#define ALT_SELECT		0x12
#define VIDEO_SCREEN_ON_OFF	0x36
#define VGA_ENABLE_VIDEO	0
#define VGA_DISABLE_VIDEO	1

#define VMI_modeAttr		0x00
#define VMI_winAAttr		0x02
#define VMI_winGran		0x04
#define VMI_winSize		0x06
#define VMI_winASeg		0x08
#define VMI_scanSize		0x10
#define VMI_physBase		0x28

/* by the mode number - 100h (vesaDtype ... vesaHres) */
#define VGA8_DT	((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_8)
#define SVGA8_DT ((DS_LARGE << DT_DISP_SIZE_OFFSET) | \
		  (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_8)
#define SVGA_DT	((DS_LARGE << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_4)
static const DisplayType vesaDtype[8] = {
    VGA8_DT, VGA8_DT, SVGA_DT, SVGA8_DT, SVGA_DT, SVGA8_DT, SVGA_DT, SVGA8_DT
};
static const word vesaHeight[8] = { 400, 480, 600, 600, 768, 768, 1024, 1024 };
static const word vesaWidth[8] = { 640, 640, 800, 800, 1024, 1024, 1280, 1280 };
static const word vesaVres[8] = { 60, 72, 80, 80, 102, 102, 136, 136 };
static const word vesaHres[8] = { 72, 72, 80, 80, 102, 102, 136, 136 };

static word W(const byte *b, unsigned o)
{
    return (word) (b[o] | b[o + 1] << 8);
}

static Boolean VidGetVesaBuffer(void)
{
    if (vesaBuf.ptr)
	return FALSE;
    return ghal_dos_mem_alloc(1024, 0, &vesaBuf) != GHAL_OK;
}

static word VidVesaCall(word ax, word bx, word cx)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = ax;
    r.ebx = bx;
    r.ecx = cx;
    r.es = vesaBuf.segment;
    if (ghal_dos_int(VIDEO_BIOS, &r) != GHAL_OK)
	return 0xffff;
    return (word) r.eax;
}

/* VidTestVESA: the mode in the BIOS's list and supported; its frame
 * buffer or window for VidSetVESA */
static Boolean VidTestVESA(word mode)
{
    const byte *b;
    const word *list;
    word ver, attr, n;
    Boolean linear;

    if (VidGetVesaBuffer())
	return TRUE;
    b = vesaBuf.ptr;
    memset(vesaBuf.ptr, 0, 512);
    memcpy(vesaBuf.ptr, "VBE2", 4);
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_GET_SVGA_INFO, 0, 0) !=
	VESA_BIOS_EXT || memcmp(b, "VESA", 4))
	return TRUE;
    ver = W(b, 0x04);
    list = ghal_dos_ptr((dword) W(b, 0x10) * 16 + W(b, 0x0e));
    if (!list)
	return TRUE;
    for (n = 0; n < 256 && list[n] != VESA_MODE_NONE && list[n] != mode;
	 n++)
	;
    if (n == 256 || list[n] != mode)
	return TRUE;
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_GET_MODE_INFO, 0, mode) !=
	VESA_BIOS_EXT)
	return TRUE;
    attr = W(b, VMI_modeAttr);
    if (!(attr & VMA_SUPPORTED))
	return TRUE;
    if (InitFileReadBoolean("screen0", "vesaLinear", &linear))
	linear = TRUE;
    vesaScan = W(b, VMI_scanSize);
    vesaLfb = 0;
    if (linear && ver >= 0x0200 && (attr & VMA_LINEAR))
	vesaLfb = (dword) b[VMI_physBase] |
		  (dword) b[VMI_physBase + 1] << 8 |
		  (dword) b[VMI_physBase + 2] << 16 |
		  (dword) b[VMI_physBase + 3] << 24;
    if (!vesaScan)
	return TRUE;
    if (vesaLfb)
	return FALSE;
    for (vesaWinNum = 0; vesaWinNum < 2; vesaWinNum++)
	if ((b[VMI_winAAttr + vesaWinNum] & VWA_RW) == VWA_RW)
	    break;
    vesaWinGran = (dword) W(b, VMI_winGran) * 1024;
    vesaWinSize = (dword) W(b, VMI_winSize) * 1024;
    vesaWinSeg = vesaWinNum < 2 ? W(b, VMI_winASeg + 2 * vesaWinNum) : 0;
    return !(vesaWinNum < 2 && vesaWinGran && vesaWinSize >= vesaWinGran &&
	     vesaWinSize <= 0x10000 && vesaWinSeg);
}

/* EnumerateDevice: the passed name against the start of each name */
static word VidEnumerateDevice(const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    for (i = 0; i < vga8NumDevices; i++) {
	for (a = name, b = vga8Devices[i].VDE_name; *a && *a == *b;
	     a++, b++)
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
    r.eax = 0x0f00;			/* GET_VMODE */
    if (ghal_dos_int(VIDEO_BIOS, &r) == GHAL_OK)
	prevVideoMode = (byte) (r.eax & 0x7f);
    vidDevPalette = Vga8Palette;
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

static void Unmap(void)
{
    if (vgaFb)
	ghal_phys_unmap(vgaFb, vgaFbSize);
    if (vgaWin)
	ghal_phys_unmap(vgaWin, vgaWinSize);
    vgaFb = vgaWin = NULL;
    vgaWinBank = 0xffff;
    vgaOpen = FALSE;
}

/* GEOS ends without DR_EXIT: the video mode before GEOS back (as
 * vga16Admin.c) */
static void VidRestoreAtEnd(void *ctx)
{
    ghal_dos_regs r;

    (void) ctx;
    memset(&r, 0, sizeof(r));
    r.eax = prevVideoMode;		/* SET_VMODE */
    ghal_dos_int(VIDEO_BIOS, &r);
}

void VidDevExit(void)
{
    ghal_dos_regs r;

    if (curDevice != 0xffff) {
	ghal_cleanup_remove(VidRestoreAtEnd, NULL);
	Unmap();
	memset(&r, 0, sizeof(r));
	r.eax = prevVideoMode;
	ghal_dos_int(VIDEO_BIOS, &r);
	curDevice = 0xffff;
    }
    ghal_dos_mem_free(&vesaBuf);
}

word VidDevTest(const char *name)
{
    word d = VidEnumerateDevice(name);

    if (d == 0xffff)
	return DP_INVALID_DEVICE;
    return VidTestVESA(vga8Devices[d].VDE_mode) ? DP_NOT_PRESENT
						 : DP_PRESENT;
}

/* VidSetVESA */
static Boolean VidSetVESA(word device)
{
    word mode = vga8Devices[device].VDE_mode, t = (word) (mode - 0x100);
    Boolean big;

    if (VidTestVESA(mode))
	return TRUE;
    /* the big pointer: screen0 bigMousePointer, else the TV mode only */
    if (InitFileReadBoolean("screen0", "bigMousePointer", &big))
	big = mode == 0x100;
    Unmap();
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_SET_MODE,
		    (word) (vesaLfb ? mode | VESA_LINEAR : mode), 0) !=
	VESA_BIOS_EXT)
	return TRUE;
    vgaW = (sword) vesaWidth[t];
    vgaH = (sword) vesaHeight[t];
    vgaScan = vesaScan;
    if (vesaLfb) {
	vgaFbSize = ((dword) vgaScan * (dword) vgaH + 0xfff) & ~(dword) 0xfff;
	if (ghal_phys_map(vesaLfb, vgaFbSize, (void **) &vgaFb) != GHAL_OK) {
	    vgaFb = NULL;
	    return TRUE;
	}
    } else {
	vgaWinNum = vesaWinNum;
	vgaWinGran = vesaWinGran;
	vgaWinSize = vesaWinSize;
	vgaWinBank = 0xffff;
	if (ghal_phys_map((dword) vesaWinSeg << 4, vgaWinSize,
			  (void **) &vgaWin) != GHAL_OK) {
	    vgaWin = NULL;
	    return TRUE;
	}
    }
    vgaOpen = TRUE;
    DriverTable.VDI_displayType = vesaDtype[t];
    DriverTable.VDI_pageH = vesaHeight[t];
    DriverTable.VDI_pageW = vesaWidth[t];
    DriverTable.VDI_vRes = vesaVres[t];
    DriverTable.VDI_hRes = vesaHres[t];
    DriverTable.VDI_bpScan = vgaScan;
    SetDevicePalette();			/* initDACs: the default palette */
    VgaPtrReset(big);
    return FALSE;
}

Boolean VidDevSet(const char *name)
{
    word d = VidEnumerateDevice(name);

    if (d == 0xffff) {
	if (curDevice == 0xffff)
	    return TRUE;
	d = curDevice;			/* alreadySet */
    }
    if (VidSetVESA(d))
	return TRUE;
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
    ghal_dos_int(VIDEO_BIOS, &r);
}
