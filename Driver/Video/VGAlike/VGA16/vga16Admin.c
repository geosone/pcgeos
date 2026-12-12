/*
 * vga16Admin.c -- after vga16Admin.asm: the device tests and the mode
 * set of the VESA 64K-color driver, and VidScreenOff/On; with the parts
 * of vidcomInfo.asm the device part keeps (the video mode before GEOS,
 * VidExit giving it back).
 *
 * As in the asm (VidFindVesaMode): a device is present when the VESA
 * BIOS lists a supported graphics mode of its size with 16 bits a pixel,
 * packed or direct 5:6:5.  dos32 sets it with its linear frame buffer
 * when the BIOS has one (VBE 2.0) and draws into it directly; else (VBE
 * 1.2, as the S3 ViRGE's BIOS) through a readable and writable window,
 * as DOS16 (vga16Utils.c).  "vesaLinear = false" in [screen0] takes the
 * window even with a linear buffer (a port addition: for BIOSes whose
 * linear buffer is broken, and to test the window on QEMU).  The BIOS
 * calls go through ghal_dos_int with a DOS buffer of the driver's own
 * (VidGetVesaBuffer).
 *
 * Not taken over: the host interface of the PM kernel (HostIfDetect,
 * HIF_SET_VIDEO_PARAMS: any size, the DPI devices), the NT DLL, the
 * window selectors (VidMapVesaWinSeg: the window is ghal_phys_map'ed).
 */
#include "vga16.h"
#include <initfile.h>

byte *vgaFb;
dword vgaFbSize;
word vgaScan;
sword vgaW, vgaH;
Boolean vgaOpen;

static ghal_dos_mem vesaBuf;		/* VidGetVesaBuffer */
static word vesaBiosMode;		/* VidFindVesaMode */
static dword vesaLfb;			/* its frame buffer */
static word vesaScan;			/* its bytes a scan line */
static byte vesaWinNum;			/* no linear buffer: the window */
static word vesaWinSeg;
static dword vesaWinGran, vesaWinSize;
static word curDevice = 0xffff;
static byte prevVideoMode = 3;
static sbyte videoEnabled = 1;

/* vga16Constant.def / vidcomConstant.def */
#define VIDEO_BIOS		0x10
#define VESA_BIOS_EXT		0x4f
#define VESA_GET_SVGA_INFO	0x00
#define VESA_GET_MODE_INFO	0x01
#define VESA_SET_MODE		0x02
#define VESA_MODE_NONE		0xffff
#define VESA_MAX_MODES		128
#define VESA_LINEAR		0x4000	/* VBE 2.0: the linear frame buffer */
#define VMA_SUPPORTED		0x0001
#define VMA_GRAPHICS		0x0010
#define VMA_LINEAR		0x0080
#define VWA_RW			0x07	/* exists, readable, writable */
#define VMM_PACKED		4
#define VMM_DIRECT		6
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
#define VMI_Xres		0x12
#define VMI_Yres		0x14
#define VMI_bitsPerPixel	0x19
#define VMI_memModel		0x1b
#define VMI_greenMaskSize	0x21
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

/* the BIOS mode of the device's size (TRUE: none) */
static Boolean VidFindVesaMode(word device)
{
    const byte *b;
    word modes[VESA_MAX_MODES], n = 0, i, w, h;
    const word *list;
    dword lin;
    word ver;
    Boolean linear;

    if (device >= vga16NumDevices || !vga16Devices[device].VDE_width)
	return TRUE;			/* DPI devices: host only */
    if (VidGetVesaBuffer())
	return TRUE;
    w = vga16Devices[device].VDE_width;
    h = vga16Devices[device].VDE_height;
    b = vesaBuf.ptr;
    memset(vesaBuf.ptr, 0, 512);
    memcpy(vesaBuf.ptr, "VBE2", 4);	/* VBE 2.0 fields wanted */
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_GET_SVGA_INFO, 0, 0) !=
	VESA_BIOS_EXT || memcmp(b, "VESA", 4))
	return TRUE;
    ver = W(b, 0x04);
    if (InitFileReadBoolean("screen0", "vesaLinear", &linear))
	linear = TRUE;
    /* the mode list first: it may be in the info block */
    lin = (dword) W(b, 0x10) * 16 + W(b, 0x0e);
    list = ghal_dos_ptr(lin);
    if (!list)
	return TRUE;
    while (n < VESA_MAX_MODES - 1 && list[n] != VESA_MODE_NONE) {
	modes[n] = list[n];
	n++;
    }
    for (i = 0; i < n; i++) {
	word attr;

	if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_GET_MODE_INFO, 0,
			modes[i]) != VESA_BIOS_EXT)
	    continue;
	attr = W(b, VMI_modeAttr);
	if ((attr & (VMA_SUPPORTED | VMA_GRAPHICS)) !=
	    (VMA_SUPPORTED | VMA_GRAPHICS))
	    continue;
	if (W(b, VMI_Xres) != w || W(b, VMI_Yres) != h ||
	    b[VMI_bitsPerPixel] != 16)
	    continue;
	if (b[VMI_memModel] != VMM_PACKED &&
	    (b[VMI_memModel] != VMM_DIRECT || b[VMI_greenMaskSize] != 6))
	    continue;
	vesaBiosMode = modes[i];
	vesaScan = W(b, VMI_scanSize);
	vesaLfb = 0;
	if (linear && ver >= 0x0200 && (attr & VMA_LINEAR))
	    vesaLfb = (dword) b[VMI_physBase] |
		      (dword) b[VMI_physBase + 1] << 8 |
		      (dword) b[VMI_physBase + 2] << 16 |
		      (dword) b[VMI_physBase + 3] << 24;
	if (!vesaScan)
	    continue;
	if (vesaLfb)
	    return FALSE;
	/* the window: A if it can read and write, else B */
	for (vesaWinNum = 0; vesaWinNum < 2; vesaWinNum++)
	    if ((b[VMI_winAAttr + vesaWinNum] & VWA_RW) == VWA_RW)
		break;
	vesaWinGran = (dword) W(b, VMI_winGran) * 1024;
	vesaWinSize = (dword) W(b, VMI_winSize) * 1024;
	vesaWinSeg = W(b, VMI_winASeg + 2 * vesaWinNum);
	if (vesaWinNum < 2 && vesaWinGran && vesaWinSize >= vesaWinGran &&
	    vesaWinSize <= 0x10000 && vesaWinSeg)
	    return FALSE;
    }
    return TRUE;
}

/* EnumerateDevice: the passed name against the start of each name */
static word VidEnumerateDevice(const char *name)
{
    word i;
    const char *a, *b;

    if (!name)
	return 0xffff;
    /* (no ansic library: a driver of the kernel's) */
    for (i = 0; i < vga16NumDevices; i++) {
	for (a = name, b = vga16Devices[i].VDE_name; *a && *a == *b;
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
 * before GEOS back, so that DOS and the error lines can be read (Port32:
 * the asm left that to the loader, which the C kernel does not have) */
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
    return VidFindVesaMode(d) ? DP_NOT_PRESENT : DP_PRESENT;
}

/* VidSetVESA */
static Boolean VidSetVESA(word device)
{
    word w;
    Boolean big;

    if (VidFindVesaMode(device))
	return TRUE;
    Unmap();
    if (VidVesaCall((VESA_BIOS_EXT << 8) | VESA_SET_MODE,
		    (word) (vesaLfb ? vesaBiosMode | VESA_LINEAR :
				   vesaBiosMode), 0) != VESA_BIOS_EXT)
	return TRUE;
    vgaW = (sword) vga16Devices[device].VDE_width;
    vgaH = (sword) vga16Devices[device].VDE_height;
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

    /* the big pointer: screen0 bigMousePointer, else 640x480 only */
    if (InitFileReadBoolean("screen0", "bigMousePointer", &big))
	big = device == 0;

    w = (word) vgaW;
    DriverTable.VDI_pageH = (word) vgaH;
    DriverTable.VDI_pageW = w;
    if (w <= 640) {
	DriverTable.VDI_vRes = DriverTable.VDI_hRes = 72;
	DriverTable.VDI_displayType =
	    (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
	    (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB;
    } else {
	DriverTable.VDI_vRes = DriverTable.VDI_hRes =
	    w <= 800 ? 80 : w <= 1024 ? 102 : 136;
	DriverTable.VDI_displayType =
	    (DS_LARGE << DT_DISP_SIZE_OFFSET) |
	    (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB;
    }
    DriverTable.VDI_bpScan = vgaScan;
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
