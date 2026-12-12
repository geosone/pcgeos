/*
 * vga24Admin.c -- after vga24Admin.asm: the device tests (VidTestVGA24
 * ..., VidTestVESA), the mode set (VidSetVESA) and VidScreenOff/On of
 * the VESA TrueColor driver; with the parts of vidcomInfo.asm the
 * device part keeps (the video mode before GEOS, VidExit giving it
 * back).
 *
 * As in the asm: a device is present when the VESA BIOS lists its mode
 * (112h, 115h, 118h, 11Bh) and calls it supported; the mode's tables
 * give the page size, the resolution and the display type.  dos32 sets
 * the mode with its linear frame buffer when the BIOS has one (VBE 2.0)
 * and draws into it directly; else (VBE 1.2) through a readable and
 * writable window, as DOS16 (vga24Utils.c).  "vesaLinear = false" in
 * [screen0] takes the window even with a linear buffer (a port
 * addition, as vga16.geo).  The BIOS calls go through ghal_dos_int with
 * a DOS buffer of the driver's own.
 *
 * Differences: the asm took separate read and write windows (A and B)
 * where a BIOS had them; the C part needs one window that reads and
 * writes (as vga16Admin.c).
 */
#include "vga24.h"
#include <initfile.h>

byte *vgaFb;
dword vgaFbSize;
byte vgaPixBytes;
word vgaScan;
sword vgaW, vgaH;
Boolean vgaOpen;

static ghal_dos_mem vesaBuf;
static dword vesaLfb;			/* the mode's frame buffer */
static word vesaScan;			/* its bytes a scan line */
static byte vesaPixBytes;		/* its bytes a pixel */
static byte vesaWinNum;			/* no linear buffer: the window */
static word vesaWinSeg;
static dword vesaWinGran, vesaWinSize;
static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

/* vga24Constant.def / vidcomConstant.def */
#define VIDEO_BIOS		0x10
#define VESA_BIOS_EXT		0x4f
#define VESA_GET_SVGA_INFO	0x00
#define VESA_GET_MODE_INFO	0x01
#define VESA_SET_MODE		0x02
#define VESA_MODE_NONE		0xffff
#define VESA_LINEAR		0x4000	/* VBE 2.0: the linear frame buffer */
#define VMA_SUPPORTED		0x0001
#define VMA_LINEAR		0x0080
#define VWA_RW			0x07	/* exists, readable, writable */
#define ALT_SELECT		0x12
#define VIDEO_SCREEN_ON_OFF	0x36
#define VGA_ENABLE_VIDEO	0
#define VGA_DISABLE_VIDEO	1

/* the VESA mode info block (VESAModeInfo) */
#define VMI_modeAttr		0x00
#define VMI_winAAttr		0x02	/* B: 0x03 */
#define VMI_winGran		0x04	/* KB */
#define VMI_winSize		0x06	/* KB */
#define VMI_winASeg		0x08	/* B: 0x0a */
#define VMI_scanSize		0x10
#define VMI_bitsPerPixel	0x19
#define VMI_physBase		0x28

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

/* the VESA BIOS with es:di at our buffer; ax as the BIOS returns it */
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

/* VidTestVESA: the device's mode in the BIOS's list and supported; its
 * frame buffer or window noted (TRUE: not there) */
static Boolean VidTestVESA(word device)
{
    const byte *b;
    const word *list;
    word mode, ver, attr, i;
    Boolean linear;

    if (device >= vga24NumDevices || VidGetVesaBuffer())
	return TRUE;
    mode = vga24Devices[device].VDE_mode;
    b = vesaBuf.ptr;
    memset(vesaBuf.ptr, 0, 512);
    memcpy(vesaBuf.ptr, "VBE2", 4);	/* VBE 2.0 fields wanted */
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_GET_SVGA_INFO, 0, 0) !=
	VESA_BIOS_EXT || memcmp(b, "VESA", 4))
	return TRUE;
    ver = W(b, 0x04);
    list = ghal_dos_ptr((dword) W(b, 0x10) * 16 + W(b, 0x0e));
    if (!list)
	return TRUE;
    for (i = 0; list[i] != VESA_MODE_NONE; i++)
	if (list[i] == mode)
	    break;
    if (list[i] != mode)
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
    /* pixelBytes: the bits a pixel rounded up to bytes; 8:8:8 in three
     * bytes or four (the S3 BIOSes' "24-bit" modes).  Port32: fewer than
     * three is no TrueColor mode, the device is not there (the asm drew
     * wrongly on one) */
    vesaPixBytes = (byte) ((b[VMI_bitsPerPixel] + 7) / 8);
    if (vesaPixBytes < 3 || vesaPixBytes > 4)
	return TRUE;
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
    /* the window: A if it can read and write, else B */
    for (vesaWinNum = 0; vesaWinNum < 2; vesaWinNum++)
	if ((b[VMI_winAAttr + vesaWinNum] & VWA_RW) == VWA_RW)
	    break;
    vesaWinGran = (dword) W(b, VMI_winGran) * 1024;
    vesaWinSize = (dword) W(b, VMI_winSize) * 1024;
    vesaWinSeg = W(b, VMI_winASeg + 2 * vesaWinNum);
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
    for (i = 0; i < vga24NumDevices; i++) {
	for (a = name, b = vga24Devices[i].VDE_name; *a && *a == *b;
	     a++, b++)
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
    r.eax = 0x0f00;			/* GET_VMODE */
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

/* the drawing goes straight to the frame buffer */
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

/* GEOS ends without DR_EXIT (a fatal error, a fault): the video mode
 * before GEOS back (as vga16Admin.c) */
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
	r.eax = prevVideoMode;		/* SET_VMODE */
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
    return VidTestVESA(d) ? DP_NOT_PRESENT : DP_PRESENT;
}

/* VidSetVESA: the mode, and the device's sizes into the DriverTable */
static Boolean VidSetVESA(word device)
{
    const Vga24Device *dev = &vga24Devices[device];

    if (VidTestVESA(device))
	return TRUE;
    Unmap();
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_SET_MODE,
		    (word) (vesaLfb ? dev->VDE_mode | VESA_LINEAR :
				   dev->VDE_mode), 0) != VESA_BIOS_EXT)
	return TRUE;
    vgaW = (sword) dev->VDE_width;
    vgaH = (sword) dev->VDE_height;
    vgaScan = vesaScan;
    vgaPixBytes = vesaPixBytes;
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
    DriverTable.VDI_displayType = dev->VDE_dtype;
    DriverTable.VDI_pageH = dev->VDE_height;
    DriverTable.VDI_pageW = dev->VDE_width;
    DriverTable.VDI_vRes = DriverTable.VDI_hRes = dev->VDE_res;
    DriverTable.VDI_bpScan = vgaScan;
    VgaPtrReset();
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
    ghal_dos_int(VIDEO_BIOS, &r);
}
