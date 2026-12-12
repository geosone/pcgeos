/*
 * test_video.c -- the C host video driver (Driver/Video: VidCom,
 * Host/) in the C kernel, on ghal_display.
 *
 * The test boots, loads hostvid.geo from SP_VIDEO_DRIVERS, sets a
 * 320x200 device and draws with a Window and a GState of its own (the
 * window system is not there yet):
 *   - nothing before DRE_SET_DEVICE; DR_VID_INFO after it;
 *   - rectangles in a rectangular mask, clipped to its bounds;
 *   - a mask region with a hole (WinValClipLine, the clip line);
 *   - a mix mode with a draw mask;
 *   - the exclusive: another GState's drawing not done, its bounds;
 *   - the pointer: shown, moved, hidden, and kept over drawing;
 *   - lines, through the mask region too;
 *   - GETBITS, PUTBITS (mono, filled, 4 and 24 bits, a mask), MOVBITS
 *     both ways over itself;
 *   - polygons (clockwise only too), regions (with a parameter),
 *     polylines with a brush, dashed lines and their pattern index,
 *     fat dashes, a bitmap's scan line along a line;
 *   - the XOR region: over drawing, following the pointer, cleared;
 *   - DR_VID_GETPIXEL, the palette, an escape, the screen off and on;
 * and reads the pixels back from the display (ghal_display_read_back).
 *
 * Built with TEST_VGA16 (dos32: ctest driver.video.vga16) the same runs
 * on the VESA 64K-color driver (vga16.geo) at 800x600: the pixels are
 * read from the frame buffer of the mode it set, the expected colors as
 * 5:6:5 keeps them (Q).  TEST_VGA16_WIN (driver.video.vga16.window)
 * makes the driver draw through the VESA window ([screen0] vesaLinear
 * false) as on a VBE 1.2 BIOS.  TEST_VGA (driver.video.vga, vga.geo) and
 * TEST_SVGA (driver.video.svga, svga.geo) read the four planes and
 * expect a color as the nearest of the 16, TEST_VGA8 (driver.video.vga8,
 * vga8.geo) reads the indices and expects the nearest of the default
 * palette; they check the dithering too.
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/videoDr.h>
#include <Internal/window.h>
#include <Internal/gstate.h>
#include <initfile.h>

#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#if defined(TEST_VGA15) || defined(TEST_VGA24)
/* the VESA 32K-color and TrueColor drivers: the frame buffer checks of
 * the 64K-color one */
#define TEST_VGA16
#endif
#ifdef TEST_EGA
/* the EGA driver: the planes of the standard VGA one */
#define TEST_VGA
#endif

#ifdef TEST_VGA16
#if defined(TEST_VGA15)
/* the VESA 32K-color driver (dos32, ctest driver.video.vga15): an
 * 800x600 device (mode 113h), the colors as 1:5:5:5 keeps them */
extern const unsigned char vga15_geode[];
extern const unsigned long vga15_geode_size;
#define DRIVER_GEODE	vga15_geode
#define DRIVER_SIZE	vga15_geode_size
#define DRIVER_NAME	"vga15.geo"
#define DEVICE_NAME	"VESA Compatible SuperVGA: 800x600 32K-color"
#define Q(c)		((unsigned long) (c) & 0xf8f8f8UL)
#elif defined(TEST_VGA24)
/* the VESA TrueColor driver (dos32, ctest driver.video.vga24): an
 * 800x600 device (mode 115h), three bytes a pixel on QEMU, the colors
 * as they are */
extern const unsigned char vga24_geode[];
extern const unsigned long vga24_geode_size;
#define DRIVER_GEODE	vga24_geode
#define DRIVER_SIZE	vga24_geode_size
#define DRIVER_NAME	"vga24.geo"
#define DEVICE_NAME	"VESA Compatible SuperVGA: 800x600 TrueColor"
#define Q(c)		((unsigned long) (c))
#else
/* the VESA 64K-color driver on the PC's video BIOS and frame buffer
 * (dos32, ctest driver.video.vga16): an 800x600 device (640x480 has the
 * big pointer), the pixels read
 * from the frame buffer, the colors as 5:6:5 keeps them */
extern const unsigned char vga16_geode[];
extern const unsigned long vga16_geode_size;
#define DRIVER_GEODE	vga16_geode
#define DRIVER_SIZE	vga16_geode_size
#define DRIVER_NAME	"vga16.geo"
#define DEVICE_NAME	"VESA Compatible SuperVGA: 800x600 64K-color"
#define Q(c)		((unsigned long) (c) & 0xf8fcf8UL)
#endif
#elif defined(TEST_VGA8)
/* the VESA 256-color driver on the PC's video BIOS and frame buffer
 * (dos32, ctest driver.video.vga8): 640x480, the pixels read from the
 * frame buffer as indices of the default palette, a color as the
 * nearest of the palette (Q) */
extern const unsigned char vga8_geode[];
extern const unsigned long vga8_geode_size;
#define DRIVER_GEODE	vga8_geode
#define DRIVER_SIZE	vga8_geode_size
#define DRIVER_NAME	"vga8.geo"
#define DEVICE_NAME	"VESA Compatible SuperVGA: 640x480 256-color"
static unsigned long Q(unsigned long c);
static byte QIndex(unsigned long c);
#elif defined(TEST_VGA)
/* the standard VGA driver on the PC's video BIOS and planes (dos32,
 * ctest driver.video.vga): 640x480 in 16 colors, the pixels read from
 * the four planes, a color as the nearest of the 16 (Q) */
#if defined(TEST_EGA)
/* (with TEST_EGA: the EGA driver, ega.geo, ctest driver.video.ega:
 * 640x350, the same planes) */
extern const unsigned char ega_geode[];
extern const unsigned long ega_geode_size;
#define DRIVER_GEODE	ega_geode
#define DRIVER_SIZE	ega_geode_size
#define DRIVER_NAME	"ega.geo"
#define DEVICE_NAME	"EGA: 640x350 16-color"
#define VGA_W		640
#define VGA_H		350
#elif defined(TEST_SVGA)
/* (with TEST_SVGA: the Super VGA 16-color driver, svga.geo, ctest
 * driver.video.svga: 800x600, the same planes) */
extern const unsigned char svga_geode[];
extern const unsigned long svga_geode_size;
#define DRIVER_GEODE	svga_geode
#define DRIVER_SIZE	svga_geode_size
#define DRIVER_NAME	"svga.geo"
#define DEVICE_NAME	"VESA Compatible Super VGA: 800x600 16-color"
#define VGA_W		800
#define VGA_H		600
#else
extern const unsigned char vga_geode[];
extern const unsigned long vga_geode_size;
#define DRIVER_GEODE	vga_geode
#define DRIVER_SIZE	vga_geode_size
#define DRIVER_NAME	"vga.geo"
#define DEVICE_NAME	"VGA: 640x480 16-color"
#define VGA_W		640
#define VGA_H		480
#endif
static unsigned long Q(unsigned long c);
static byte QIndex(unsigned long c);
#else
extern const unsigned char hostvid_geode[];
extern const unsigned long hostvid_geode_size;
#define DRIVER_GEODE	hostvid_geode
#define DRIVER_SIZE	hostvid_geode_size
#define DRIVER_NAME	"hostvid.geo"
#define DEVICE_NAME	"Host Display: 320x200"
#define Q(c)		((unsigned long) (c))
#endif

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverInfoStruct *dis;
static union { Window w; byte b[2048]; } win;
static GState gs;

#define WHITE	Q(0xffffffUL)
#define RED	Q(0xff0000UL)
#define BLUE	Q(0x0000ffUL)
#ifdef TEST_VGA8
/* the pointer inverts by XOR 0Fh of the index (vga8Pointer.asm) */
#define PTRINV(c)	Entry((byte) (QIndex(c) ^ 0x0f))
static unsigned long Entry(byte i);
#else
#define PTRINV(c)	Q(~(c) & 0xffffff)
#endif

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

#if defined(TEST_VGA16) || defined(TEST_VGA8)
#ifdef TEST_VGA8
#define FB_W	640
#define FB_H	480
#define FB_BITS	8
#else
#define FB_W	800
#define FB_H	600
#if defined(TEST_VGA15)
#define FB_BITS	15
#elif defined(TEST_VGA24)
#define FB_BITS	24
#else
#define FB_BITS	16
#endif
#endif
static const uint16_t *fb;
static const byte *vesaWin;			/* no linear buffer: the window */
static unsigned fbScan, winNum, winGran;

/* the frame buffer of the mode the driver set, asked of the BIOS: the
 * linear one, else (VBE 1.2, or TEST_VGA16_WIN) the window */
static void MapFrameBuffer(void)
{
    ghal_dos_mem m;
    ghal_dos_regs r;
    const byte *b;
    uint32_t lfb;
    void *p;

    CHECK(ghal_dos_mem_alloc(256, 0, &m) == GHAL_OK);
    if (!m.ptr)
	return;
    memset(&r, 0, sizeof(r));
    r.eax = 0x4f03;			/* the current mode */
    CHECK(ghal_dos_int(0x10, &r) == GHAL_OK && (r.eax & 0xffff) == 0x4f);
    r.ecx = r.ebx & 0x3fff;
    r.eax = 0x4f01;
    r.es = m.segment;
    r.edi = 0;
    CHECK(ghal_dos_int(0x10, &r) == GHAL_OK && (r.eax & 0xffff) == 0x4f);
    b = m.ptr;
    printf("mode %lx: %ux%u, %u bits\n", (unsigned long) r.ecx,
	   b[0x12] | b[0x13] << 8, b[0x14] | b[0x15] << 8, b[0x19]);
    CHECK((b[0x12] | b[0x13] << 8) == FB_W && b[0x19] == FB_BITS);
    fbScan = (unsigned) (b[0x10] | b[0x11] << 8);
    lfb = (uint32_t) b[0x28] | (uint32_t) b[0x29] << 8 |
	  (uint32_t) b[0x2a] << 16 | (uint32_t) b[0x2b] << 24;
#if !defined(TEST_VGA16_WIN) && !defined(TEST_VGA8_WIN)
    if ((b[0] & 0x80) && lfb) {
	printf("linear frame buffer at %lx\n", (unsigned long) lfb);
	CHECK(ghal_phys_map(lfb, fbScan * FB_H, &p) == GHAL_OK);
	fb = p;
    } else
#endif
    {
	winNum = (b[2] & 7) == 7 ? 0 : 1;
	winGran = (unsigned) (b[4] | b[5] << 8) * 1024;
	lfb = (uint32_t) (b[8 + 2 * winNum] | b[9 + 2 * winNum] << 8) << 4;
	printf("window %c at %lx, granularity %u\n", 'A' + winNum,
	       (unsigned long) lfb, winGran);
	CHECK(winGran && ghal_phys_map(lfb, 0x10000, &p) == GHAL_OK);
	vesaWin = p;
    }
    ghal_dos_mem_free(&m);
}

/* the window at off: as the driver left it afterwards */
static uint16_t WinRead(uint32_t off)
{
    ghal_dos_regs r;
    unsigned was;
    uint16_t v;

    memset(&r, 0, sizeof(r));
    r.eax = 0x4f05;
    r.ebx = 0x100 | winNum;		/* get */
    ghal_dos_int(0x10, &r);
    was = r.edx & 0xffff;
    memset(&r, 0, sizeof(r));
    r.eax = 0x4f05;
    r.ebx = winNum;
    r.edx = off / winGran;
    ghal_dos_int(0x10, &r);
#if defined(TEST_VGA8) || defined(TEST_VGA24)
    v = vesaWin[off % winGran];
#else
    v = *(const uint16_t *) (vesaWin + off % winGran);
#endif
    memset(&r, 0, sizeof(r));
    r.eax = 0x4f05;
    r.ebx = winNum;
    r.edx = was;
    ghal_dos_int(0x10, &r);
    return v;
}

#ifdef TEST_VGA8
/* the kernel's default palette and its MapRGBtoIndex (graphicsInt.h) */
extern const byte grDefaultPalette[256 * 3];
byte GrMapRGBtoIndex(const byte *palette, word last, byte red, byte green,
		     byte blue);

static byte QIndex(unsigned long c)
{
    return GrMapRGBtoIndex(grDefaultPalette, 255, (byte) (c >> 16),
			   (byte) (c >> 8), (byte) c);
}

static unsigned long Entry(byte i)
{
    const byte *e = &grDefaultPalette[i * 3];

    return (unsigned long) e[0] << 16 | (unsigned long) e[1] << 8 | e[2];
}

static unsigned long Q(unsigned long c)
{
    return Entry(QIndex(c));
}

/* an index of the default palette */
static unsigned long Pixel(int x, int y)
{
    uint32_t off = (uint32_t) y * fbScan + (uint32_t) x;

    if (fb)
	return Entry(((const byte *) fb)[off]);
    if (vesaWin)
	return Entry((byte) WinRead(off));
    return 0xdeadbe;
}
#else
#if defined(TEST_VGA24)
/* the three bytes of a pixel (blue, green, red), each through the
 * window where there is no linear buffer */
static unsigned long Pixel(int x, int y)
{
    uint32_t off = (uint32_t) y * fbScan + (uint32_t) x * 3;
    const byte *p;

    if (fb) {
	p = (const byte *) fb + off;
	return (unsigned long) p[2] << 16 | (unsigned long) p[1] << 8 | p[0];
    }
    if (vesaWin)
	return (unsigned long) (WinRead(off + 2) & 0xff) << 16 |
	       (unsigned long) (WinRead(off + 1) & 0xff) << 8 |
	       (WinRead(off) & 0xff);
    return 0xdeadbe;
}
#else
/* CLR24GetPixel of vga16Macro.def (1:5:5:5 for the 32K-color driver) */
static unsigned long Pixel(int x, int y)
{
    uint32_t off = (uint32_t) y * fbScan + (uint32_t) x * 2;
    uint16_t v;

    if (fb)
	v = *(const uint16_t *) ((const byte *) fb + off);
    else if (vesaWin)
	v = WinRead(off);
    else
	return 0xdeadbe;
#ifdef TEST_VGA15
    return (unsigned long) (v & 0x7c00) << 9 | (unsigned long) (v & 0x03e0) << 6 |
	   (unsigned long) (v & 0x001f) << 3;
#else
    return (unsigned long) (v & 0xf800) << 8 | (unsigned long) (v & 0x07e0) << 5 |
	   (unsigned long) (v & 0x001f) << 3;
#endif
}
#endif
#endif
#elif defined(TEST_VGA)
/* the 16 colors of the default palette (vgacomPalette.asm) */
static const unsigned long vgaColors[16] = {
    0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500,
    0xaaaaaa, 0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff,
    0xffff55, 0xffffff
};
static const byte *planes;

/* the nearest of the 16 as the kernel's MapRGBtoIndex finds it */
static byte QIndex(unsigned long c)
{
    unsigned best = 0xffff, d, i, k, m, x[3];
    byte index = 0;

    for (i = 0; i < 16; i++) {
	m = 0;
	d = 0;
	for (k = 0; k < 3; k++) {
	    unsigned a = (unsigned) (c >> (16 - 8 * k)) & 0xff;
	    unsigned b = (unsigned) (vgaColors[i] >> (16 - 8 * k)) & 0xff;

	    x[k] = a > b ? a - b : b - a;
	    d += x[k];
	    if (x[k] >= m)
		m = x[k];
	}
	if (d + m < best) {
	    best = d + m;
	    index = (byte) i;
	}
    }
    return index;
}

static unsigned long Q(unsigned long c)
{
    return vgaColors[QIndex(c)];
}

/* the four planes at A0000h, a plane at a time (read map select) */
static unsigned long Pixel(int x, int y)
{
    unsigned p, i = 0;
    byte bit = (byte) (0x80 >> (x & 7));

    if (!planes)
	return 0xdeadbe;
    for (p = 0; p < 4; p++) {
	ghal_io_out16(0x3ce, (uint16_t) (0x04 | p << 8));
	if (planes[(unsigned) y * (VGA_W / 8) + (unsigned) x / 8] & bit)
	    i |= 1u << p;
    }
    ghal_io_out16(0x3ce, 0x0004);
    return vgaColors[i];
}
#else
static unsigned long Pixel(int x, int y)
{
    return ghal_display_read_back(x, y) & 0xffffff;
}
#endif

static void SetMask(sword l, sword t, sword r, sword b, Boolean simple)
{
    win.w.W_maskRect.R_left = l;
    win.w.W_maskRect.R_top = t;
    win.w.W_maskRect.R_right = r;
    win.w.W_maskRect.R_bottom = b;
    win.w.W_grFlags = (WinGrFlags) (WGF_MASK_VALID |
				    (simple ? WGF_MASK_SIMPLE : 0));
    win.w.W_clipRect.R_top = (sword) EOREGREC;	/* clip line not valid */
    win.w.W_clipRect.R_bottom = (sword) EOREGREC;
}

static void SetColor(unsigned long rgb)
{
    gs.GS_areaAttr.CA_colorRGB.RGB_red = (byte) (rgb >> 16);
    gs.GS_areaAttr.CA_colorRGB.RGB_green = (byte) (rgb >> 8);
    gs.GS_areaAttr.CA_colorRGB.RGB_blue = (byte) rgb;
#if defined(TEST_VGA) || defined(TEST_VGA8)
    /* GrSetColor's index: the nearest of the palette (no dithering) */
    gs.GS_areaAttr.CA_colorIndex = QIndex(rgb);
#endif
}

static Boolean Rect(int l, int t, int r, int b)
{
    DriverRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = (word) l;
    regs.DR_bx = (word) t;
    regs.DR_cx = (word) r;
    regs.DR_dx = (word) b;
    regs.DR_dsSi = &gs;
    regs.DR_si = offsetof(GState, GS_areaAttr);
    regs.DR_esDi = &win.w;
    return DriverCall(dis, DR_VID_RECT, &regs);
}

static Boolean Line(int x1, int y1, int x2, int y2)
{
    DriverRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = (word) x1;
    regs.DR_bx = (word) y1;
    regs.DR_cx = (word) x2;
    regs.DR_dx = (word) y2;
    regs.DR_dsSi = &gs;
    regs.DR_si = offsetof(GState, GS_areaAttr);
    regs.DR_esDi = &win.w;
    return DriverCall(dis, DR_VID_LINE, &regs);
}

/* a function with a far pointer (DR_farPtr), the area attributes */
static Boolean Far(word f, dword ax, dword cx, dword bx, void *p)
{
    DriverRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = ax;
    regs.DR_bx = bx;
    regs.DR_cx = cx;
    regs.DR_dsSi = &gs;
    regs.DR_si = offsetof(GState, GS_areaAttr);
    regs.DR_esDi = &win.w;
    regs.DR_farPtr = p;
    return DriverCall(dis, f, &regs);
}

static Boolean PutBits(int x, int y, PutBitsArgs *pba)
{
    DriverRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = (word) x;
    regs.DR_bx = (word) y;
    regs.DR_dsSi = &gs;
    regs.DR_esDi = &win.w;
    regs.DR_bpPtr = pba;
    return DriverCall(dis, DR_VID_PUTBITS, &regs);
}

static void Call(word f, dword ax, dword bx)
{
    DriverRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.DR_ax = ax;
    regs.DR_bx = bx;
    CHECK(!DriverCall(dis, f, &regs));
}

int main(int argc, char **argv)
{
    static const sword region[] = {
	9, (sword) EOREGREC,
	29, 10, 99, (sword) EOREGREC,
	39, 10, 39, 60, 99, (sword) EOREGREC,
	59, 10, 99, (sword) EOREGREC,
	(sword) EOREGREC
    };
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    VideoDriverInfo *vdi;
    DriverRegs r;
    word *chunk;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GVDTOP");
    } else
	strcpy(top, "GVDTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/" DRIVER_NAME, DRIVER_GEODE, DRIVER_SIZE);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    FileSetStandardPath(SP_VIDEO_DRIVERS);
    drv = GeodeUseDriver(DRIVER_NAME, VIDEO_PROTO_MAJOR,
			 VIDEO_PROTO_MINOR, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoadError %d\n", (int) e);
	return 1;
    }
    dis = GeodeInfoDriver(drv);
    vdi = (VideoDriverInfo *) dis;
    CHECK(dis->DIS_driverType == DRIVER_TYPE_VIDEO &&
	  (dis->DIS_driverAttributes & DA_HAS_EXTENDED_INFO));

    /* no device yet */
    memset(&r, 0, sizeof(r));
    CHECK(DriverCall(dis, DR_VID_INFO, &r));
    CHECK(vdi->VDI_device == 0xffff);
    memset(&r, 0, sizeof(r));
#if defined(TEST_VGA16_WIN) || defined(TEST_VGA8_WIN)
    InitFileWriteBoolean("screen0", "vesaLinear", FALSE);
#endif
    r.DR_dsSi = DEVICE_NAME;
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DR_VID_INFO, &r) && r.DR_dsSi == vdi);
#ifdef TEST_VGA
    CHECK(vdi->VDI_device == 0 && vdi->VDI_bmFormat == BMF_4BIT &&
	  vdi->VDI_nColors == 4);
    CHECK(vdi->VDI_pageW == VGA_W && vdi->VDI_pageH == VGA_H);
    {
	void *p;

	CHECK(ghal_phys_map(0xa0000, 0x10000, &p) == GHAL_OK);
	planes = p;
    }
#elif defined(TEST_VGA16)
    /* the second device of the table (VideoDevice 2) */
    CHECK(vdi->VDI_device == 2 && vdi->VDI_bmFormat == BMF_24BIT);
#elif defined(TEST_VGA8)
    CHECK(vdi->VDI_device == 0 && vdi->VDI_bmFormat == BMF_8BIT &&
	  vdi->VDI_nColors == 8);
    CHECK(vdi->VDI_pageW == 640 && vdi->VDI_pageH == 480);
    MapFrameBuffer();
#else
    CHECK(vdi->VDI_device == 0 && vdi->VDI_bmFormat == BMF_24BIT);
#endif
#if defined(TEST_VGA) || defined(TEST_VGA8)
#elif defined(TEST_VGA16)
    CHECK(vdi->VDI_pageW == 800 && vdi->VDI_pageH == 600);
    MapFrameBuffer();
#else
    if (!getenv("GEOS_DISPLAY"))
	CHECK(vdi->VDI_pageW == 320 && vdi->VDI_pageH == 200);
#endif

    /* the window: the mask region is a chunk of its block */
    chunk = (word *) (win.b + 1024);
    chunk[0] = 1024 + 2;
    memcpy(chunk + 1, region, sizeof(region));
    win.w.W_maskReg = 1024;
    gs.GS_header.LMBH_handle = 0x1230;
    gs.GS_mixMode = MM_COPY;
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY;

    /* a rectangular mask: the whole screen, then clipped */
    SetMask(0, 0, 319, 199, TRUE);
    SetColor(WHITE);
    CHECK(!Rect(0, 0, 319, 199));
    CHECK(Pixel(0, 0) == WHITE && Pixel(319, 199) == WHITE);
    SetColor(RED);
    Rect(5, 5, 14, 9);
    CHECK(Pixel(5, 5) == RED && Pixel(14, 9) == RED);
    CHECK(Pixel(15, 5) == WHITE && Pixel(5, 10) == WHITE &&
	  Pixel(4, 5) == WHITE);
    Call(DR_VID_GETPIXEL, 5, 5);
    memset(&r, 0, sizeof(r));
    r.DR_ax = 5;
    r.DR_bx = 5;
    DriverCall(dis, DR_VID_GETPIXEL, &r);
    CHECK((r.DR_ax & 0xff) == (RED >> 16) && r.DR_bx == 0);	/* al r, bl g, bh b */
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    SetMask(10, 10, 99, 59, TRUE);
    SetColor(BLUE);
    Rect(-50, -50, 400, 300);
    CHECK(Pixel(9, 10) == WHITE && Pixel(10, 9) == WHITE);
    CHECK(Pixel(10, 10) == BLUE && Pixel(99, 59) == BLUE);
    CHECK(Pixel(100, 59) == WHITE && Pixel(99, 60) == WHITE);

    /* the mask region with its hole at 40..59 x 30..39 */
    SetMask(0, 0, 319, 199, TRUE);
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    SetMask(10, 10, 99, 59, FALSE);
    SetColor(RED);
    Rect(0, 0, 319, 199);
    CHECK(Pixel(45, 35) == WHITE);			/* the hole */
    CHECK(Pixel(39, 35) == RED && Pixel(60, 35) == RED);
    CHECK(Pixel(40, 35) == WHITE && Pixel(59, 39) == WHITE);
    CHECK(Pixel(45, 29) == RED && Pixel(45, 40) == RED);
    CHECK(Pixel(10, 10) == RED && Pixel(99, 59) == RED);
    CHECK(Pixel(9, 20) == WHITE && Pixel(100, 20) == WHITE &&
	  Pixel(50, 60) == WHITE);
    /* the clip line went down the region; back up for a rectangle
     * in the hole's band only */
    SetColor(BLUE);
    Rect(30, 32, 70, 33);
    CHECK(Pixel(30, 32) == BLUE && Pixel(70, 33) == BLUE &&
	  Pixel(50, 32) == WHITE);
    CHECK(win.w.W_clipRect.R_top == 30 && win.w.W_clipRect.R_bottom == 39);
    CHECK(!(win.w.W_grFlags & WGF_CLIP_SIMPLE) &&
	  win.w.W_clipRect.R_left == 10 && win.w.W_clipRect.R_right == 99);

    /* a draw mask, every other pixel, XOR */
    SetMask(0, 0, 319, 199, TRUE);
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    gs.GS_areaAttr.CA_flags = 0;
    memset(gs.GS_areaAttr.CA_mask, 0xaa, sizeof(DrawMask));
    gs.GS_mixMode = MM_XOR;
    SetColor(WHITE);
    Rect(200, 100, 207, 101);
    CHECK(Pixel(200, 100) == 0 && Pixel(201, 100) == WHITE &&
	  Pixel(206, 101) == 0 && Pixel(207, 101) == WHITE);
    gs.GS_mixMode = MM_COPY;
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY;

    /* the exclusive: another GState does not draw */
    Call(DR_VID_START_EXCLUSIVE, 0, 0x4560);
    memset(&r, 0, sizeof(r));
    DriverCall(dis, DR_VID_GET_EXCLUSIVE, &r);
    CHECK(r.DR_bx == 0x4560);
    SetColor(RED);
    CHECK(!Rect(20, 20, 30, 25));
    CHECK(!Rect(300, 190, 400, 300));
    CHECK(Pixel(25, 22) == WHITE && Pixel(310, 195) == WHITE);
    memset(&r, 0, sizeof(r));
    r.DR_bx = 0x4560;
    DriverCall(dis, DR_VID_END_EXCLUSIVE, &r);
    CHECK(r.DR_ax != 0 && r.DR_si == 20 && r.DR_di == 20 &&
	  r.DR_cx == 319 && r.DR_dx == 199);
    Call(DR_VID_START_EXCLUSIVE, 0, 0x1230);	/* ours: drawn */
    Rect(20, 20, 30, 25);
    CHECK(Pixel(25, 22) == RED);
    memset(&r, 0, sizeof(r));
    r.DR_bx = 0x1230;
    DriverCall(dis, DR_VID_END_EXCLUSIVE, &r);
    CHECK(r.DR_ax == 0);

    /* the pointer, the default arrow: hidden until shown */
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    Call(DR_VID_MOVEPTR, 100, 100);
    CHECK(Pixel(101, 101) == WHITE);
    Call(DR_VID_SHOWPTR, 0, 0);
    CHECK(Pixel(100, 100) == WHITE && Pixel(101, 101) == 0 &&
	  Pixel(105, 101) == WHITE);
    Call(DR_VID_MOVEPTR, 150, 120);
    CHECK(Pixel(101, 101) == WHITE && Pixel(151, 121) == 0);
    /* drawing under it: the pointer stays on top */
    SetColor(RED);
    Rect(140, 110, 170, 140);
    CHECK(Pixel(151, 121) == 0 && Pixel(155, 121) == RED &&
	  Pixel(140, 110) == RED);
    Call(DR_VID_HIDEPTR, 0, 0);
    CHECK(Pixel(151, 121) == RED && Pixel(150, 120) == RED);
    Call(DR_VID_HIDEPTR, 0, 0);		/* nested */
    Call(DR_VID_SHOWPTR, 0, 0);
    CHECK(Pixel(151, 121) == RED);
    Call(DR_VID_SHOWPTR, 0, 0);
    CHECK(Pixel(151, 121) == 0);
    /* a pointer of our own: 8x2, hot spot 1,1; black, white, inverted */
    {
	static const byte ptr[sizeof(PointerDef) + 4] = {
	    8, 2, 1, 1,
	    0xc0, 0x00,		/* mask */
	    0x40, 0x80		/* image */
	};
	memset(&r, 0, sizeof(r));
	r.DR_dsSi = (void *) ptr;
	CHECK(!DriverCall(dis, DR_VID_SETPTR, &r));
	CHECK(Pixel(149, 119) == 0 && Pixel(150, 119) == WHITE &&
	      Pixel(149, 120) == PTRINV(RED) && Pixel(151, 121) == RED);
	Call(DR_VID_HIDEPTR, 0, 0);
	CHECK(Pixel(149, 119) == RED && Pixel(149, 120) == RED);
    }

    /* lines: across the hole of the mask region, both ends drawn */
    SetMask(0, 0, 319, 199, TRUE);
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    Call(DR_VID_HIDEPTR, 0, 0);
    Call(DR_VID_SHOWPTR, 0, 0);
    Call(DR_VID_HIDEPTR, 0, 0);		/* the pointer out of the way */
    SetColor(RED);
    CHECK(!Line(0, 0, 9, 9));
    CHECK(Pixel(0, 0) == RED && Pixel(5, 5) == RED && Pixel(9, 9) == RED &&
	  Pixel(10, 10) == WHITE && Pixel(1, 0) == WHITE);
    Line(20, 5, 20, 1);				/* vertical, backwards */
    CHECK(Pixel(20, 1) == RED && Pixel(20, 5) == RED && Pixel(20, 0) == WHITE);
    Line(30, 3, 40, 5);				/* x major: runs */
    CHECK(Pixel(30, 3) == RED && Pixel(40, 5) == RED && Pixel(35, 4) == RED);
    {
	int x, n = 0;
	for (x = 30; x <= 40; x++)
	    n += (Pixel(x, 3) == RED) + (Pixel(x, 4) == RED) +
		 (Pixel(x, 5) == RED);
	CHECK(n == 11);				/* one pixel a column */
    }
    Line(50, 0, 52, 8);				/* y major */
    CHECK(Pixel(50, 0) == RED && Pixel(52, 8) == RED);
    SetMask(10, 10, 99, 59, FALSE);
    SetColor(BLUE);
    Line(0, 35, 200, 35);
    CHECK(Pixel(9, 35) == WHITE && Pixel(10, 35) == BLUE &&
	  Pixel(39, 35) == BLUE && Pixel(45, 35) == WHITE &&
	  Pixel(60, 35) == BLUE && Pixel(99, 35) == BLUE &&
	  Pixel(100, 35) == WHITE);

    /* GETBITS, PUTBITS */
    SetMask(0, 0, 319, 199, TRUE);
    {
	static union { Bitmap bm; byte b[sizeof(Bitmap) + 3 * 4 * 2]; } got;
	static const byte mono[2] = { 0xa0, 0x50 };	/* 4 x 2 */
	static const byte rgb[3 * 3] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
	static const byte idx4[2] = { 0x4f, 0x10 };	/* red white, blue blk */
	static const byte masked[2 * 2] = { 0x80, 0xff, 0x40, 0x00 };
	PutBitsArgs pba;

	SetColor(WHITE);
	Rect(0, 0, 319, 199);
	SetColor(RED);
	Rect(100, 100, 101, 100);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 100;
	r.DR_bx = 100;
	r.DR_cx = 4;
	r.DR_dx = 3;
	r.DR_bpPtr = &got;
	r.DR_si = sizeof(got);			/* room for two lines */
	CHECK(!DriverCall(dis, DR_VID_GETBITS, &r));
	CHECK(got.bm.B_width == 4 && got.bm.B_height == 2 &&
	      got.bm.B_type == BMF_24BIT && got.bm.B_compact == 0);
	CHECK(got.b[sizeof(Bitmap)] == (byte) (RED >> 16) &&
	  got.b[sizeof(Bitmap) + 1] == 0 &&
	  got.b[sizeof(Bitmap) + 6] == (byte) WHITE &&
	  got.b[sizeof(Bitmap) + 7] == (byte) (WHITE >> 8));

	memset(&pba, 0, sizeof(pba));
	pba.PBA_bm.B_width = 4;
	pba.PBA_bm.B_height = 2;
	pba.PBA_bm.B_type = BMF_MONO;
	pba.PBA_data = mono;
	pba.PBA_size = 1;
	CHECK(!PutBits(10, 150, &pba));
	CHECK(Pixel(10, 150) == 0 && Pixel(11, 150) == WHITE &&
	      Pixel(12, 150) == 0 && Pixel(11, 151) == 0 &&
	      Pixel(10, 151) == WHITE && Pixel(14, 150) == WHITE);
	/* filled: the 1s in the area color, the 0s left */
	SetColor(RED);
	Rect(10, 150, 13, 151);
	SetColor(BLUE);
	pba.PBA_flags = PBF_FILL_MASK;
	PutBits(10, 150, &pba);
	CHECK(Pixel(10, 150) == BLUE && Pixel(11, 150) == RED &&
	      Pixel(11, 151) == BLUE);
	pba.PBA_flags = 0;
	/* 24 bits, 3 x 1 */
	pba.PBA_bm.B_width = 3;
	pba.PBA_bm.B_height = 1;
	pba.PBA_bm.B_type = BMF_24BIT;
	pba.PBA_data = rgb;
	pba.PBA_size = 9;
	PutBits(20, 150, &pba);
	CHECK(Pixel(20, 150) == Q(0x010203) && Pixel(22, 150) == Q(0x070809));
	/* 4 bits through the driver's palette (the standard colors) */
	pba.PBA_bm.B_width = 2;
	pba.PBA_bm.B_height = 2;
	pba.PBA_bm.B_type = BMF_4BIT;
	pba.PBA_data = idx4;
	pba.PBA_size = 1;
	PutBits(30, 150, &pba);
	CHECK(Pixel(30, 150) == Q(0xaa0000) && Pixel(31, 150) == WHITE &&
	      Pixel(30, 151) == Q(0x0000aa) && Pixel(31, 151) == 0);
#if defined(TEST_VGA) || defined(TEST_VGA8)
	/* a palette of the device's indices (BMPT_INDEX, as the kernel's
	 * InitBitmapPalette makes it for a palette device): pixel 4 is
	 * index 1 (blue), pixel 15 index 4 (red) */
	{
	    static byte map[256];

	    map[0x04] = 1;
	    map[0x0f] = 4;
	    map[0x01] = 0;
	    map[0x00] = 15;
	    pba.PBA_bm.B_type = BMF_4BIT | BMT_PALETTE;
	    pba.PBA_pal = map;
	    pba.PBA_flags = PBF_PAL_TYPE;
	    PutBits(30, 150, &pba);
	    CHECK(Pixel(30, 150) == Q(0x0000aa) && Pixel(31, 150) == Q(0xaa0000) &&
		  Pixel(31, 151) == WHITE);
	    pba.PBA_pal = NULL;
	    pba.PBA_flags = 0;
	}
#endif
	/* with a mask: only the masked-in pixels */
	SetColor(WHITE);
	Rect(40, 150, 49, 151);
	pba.PBA_bm.B_width = 8;
	pba.PBA_bm.B_height = 2;
	pba.PBA_bm.B_type = BMF_MONO | BMT_MASK;
	pba.PBA_data = masked;
	pba.PBA_size = 2;
	PutBits(40, 150, &pba);
	CHECK(Pixel(40, 150) == 0 && Pixel(41, 150) == WHITE &&
	      Pixel(41, 151) == WHITE && Pixel(40, 151) == WHITE);
    }

    /* MOVBITS: down and right, overlapping */
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    SetColor(RED);
    Rect(200, 20, 209, 29);
    SetColor(BLUE);
    Rect(200, 20, 200, 20);
    memset(&r, 0, sizeof(r));
    r.DR_ax = 200;
    r.DR_bx = 20;
    r.DR_cx = 205;
    r.DR_dx = 25;
    r.DR_si = 10;
    r.DR_bp = 10;
    r.DR_dsSi = &gs;
    r.DR_esDi = &win.w;
    CHECK(!DriverCall(dis, DR_VID_MOVBITS, &r));
    CHECK(Pixel(205, 25) == BLUE && Pixel(214, 34) == RED &&
	  Pixel(206, 26) == RED && Pixel(215, 35) == WHITE);
    /* and back up, overlapping */
    r.DR_ax = 205;
    r.DR_bx = 25;
    r.DR_cx = 200;
    r.DR_dx = 20;
    CHECK(!DriverCall(dis, DR_VID_MOVBITS, &r));
    CHECK(Pixel(200, 20) == BLUE && Pixel(209, 29) == RED);

    /* polygons, regions, polylines, dashes, bits along a line */
    SetMask(0, 0, 319, 199, TRUE);
    SetColor(WHITE);
    Rect(0, 0, 319, 199);
    SetColor(RED);
    gs.GS_lineAttr = gs.GS_areaAttr;
    {
	static const Point tri[3] = { {100, 100}, {120, 100}, {100, 120} };
	static const Point back[3] = { {200, 100}, {200, 120}, {220, 100} };
	CHECK(!Far(DR_VID_POLYGON, 0, 3, 0, (void *) tri));
	CHECK(Pixel(105, 105) == RED && Pixel(120, 100) == RED &&
	      Pixel(100, 120) == RED && Pixel(110, 110) == RED &&
	      Pixel(115, 115) == WHITE && Pixel(99, 100) == WHITE &&
	      Pixel(100, 121) == WHITE);
	/* only clockwise: these go the other way round */
	Far(DR_VID_POLYGON, 1, 3, 0, (void *) back);
	CHECK(Pixel(205, 105) == WHITE);
	Far(DR_VID_POLYGON, 0, 3, 0, (void *) back);
	CHECK(Pixel(205, 105) == RED);
	/* the exclusive: not drawn, its bounds */
	Call(DR_VID_START_EXCLUSIVE, 0, 0x4560);
	Far(DR_VID_POLYGON, 0, 3, 0, (void *) tri);
	memset(&r, 0, sizeof(r));
	r.DR_bx = 0x4560;
	DriverCall(dis, DR_VID_END_EXCLUSIVE, &r);
	CHECK(r.DR_ax && r.DR_si == 100 && r.DR_di == 100 &&
	      r.DR_cx == 120 && r.DR_dx == 120);
    }
    {
	static const word rgn[] = {
	    0, 0, 9, 9,
	    (word) -1, EOREGREC,
	    4, 0, 9, EOREGREC,
	    9, 0, 4, EOREGREC,
	    EOREGREC
	};
	static const word prgn[] = {		/* right: PARAM_0 */
	    0, 0, PARAM_0, 4,
	    (word) -1, EOREGREC,
	    4, 0, PARAM_0, EOREGREC,
	    EOREGREC
	};
	static sword params[4] = { 7, 0, 0, 0 };
	Far(DR_VID_REGION, 50, 0, 150, (void *) rgn);
	CHECK(Pixel(50, 150) == RED && Pixel(59, 154) == RED &&
	      Pixel(59, 155) == WHITE && Pixel(54, 159) == RED &&
	      Pixel(55, 159) == WHITE && Pixel(50, 149) == WHITE &&
	      Pixel(50, 160) == WHITE);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 200;
	r.DR_bx = 50;
	r.DR_dsSi = &gs;
	r.DR_si = offsetof(GState, GS_areaAttr);
	r.DR_esDi = &win.w;
	r.DR_farPtr = (void *) prgn;
	r.DR_bpPtr = params;
	CHECK(!DriverCall(dis, DR_VID_REGION, &r));
	CHECK(Pixel(207, 54) == RED && Pixel(208, 54) == WHITE &&
	      Pixel(200, 50) == RED);
    }
    {
	static const sword pl[] = {
	    10, 10, 20, 10, 20, 15, SEPARATOR,
	    30, 10, 30, 12, SEPARATOR, SEPARATOR
	};
	/* a brush 3 wide, 2 high */
	CHECK(!Far(DR_VID_POLYLINE, (2 << 8) | 3, 0, 0, (void *) pl));
	CHECK(Pixel(10, 10) == RED && Pixel(22, 11) == RED &&
	      Pixel(23, 11) == WHITE && Pixel(10, 12) == WHITE &&
	      Pixel(22, 16) == RED && Pixel(22, 17) == WHITE &&
	      Pixel(32, 13) == RED && Pixel(29, 10) == WHITE &&
	      Pixel(25, 12) == WHITE);
    }
    {
	static const WWFixed patt[2] = { {0, 2}, {0, 3} };	/* on 2, off 3 */
	static const char l0[] = "XX...XX...", l1[] = "X...XX...X",
	    l2[] = ".XX...XX..";
	DashInfo di;
	int x, ok;

	memset(&di, 0, sizeof(di));
	di.DI_patt = patt;
	di.DI_nPairs = 1;
	di.DI_pt1.P_x = 10;
	di.DI_pt1.P_y = 50;
	di.DI_pt2.P_x = 19;
	di.DI_pt2.P_y = 50;
	CHECK(!Far(DR_VID_DASH_LINE, 0, 0, 0, &di));
	for (ok = 1, x = 0; x < 10; x++)
	    ok &= (Pixel(10 + x, 50) == RED) == (l0[x] == 'X');
	CHECK(ok && di.DI_pattIdx == 0);
	di.DI_pattIdx = 1;
	di.DI_pt1.P_y = di.DI_pt2.P_y = 52;
	Far(DR_VID_DASH_LINE, 0, 0, 0, &di);
	for (ok = 1, x = 0; x < 10; x++)
	    ok &= (Pixel(10 + x, 52) == RED) == (l1[x] == 'X');
	CHECK(ok && di.DI_pattIdx == 1);
	di.DI_pattIdx = 0;			/* without the first pixel */
	di.DI_pt1.P_y = di.DI_pt2.P_y = 54;
	Far(DR_VID_DASH_LINE, 1, 0, 0, &di);
	for (ok = 1, x = 0; x < 10; x++)
	    ok &= (Pixel(10 + x, 54) == RED) == (l2[x] == 'X');
	CHECK(ok && di.DI_pattIdx == 4);
	di.DI_patt = NULL;			/* solid */
	di.DI_pt1.P_y = di.DI_pt2.P_y = 56;
	Far(DR_VID_DASH_LINE, 0, 0, 0, &di);
	CHECK(Pixel(10, 56) == RED && Pixel(19, 56) == RED);
	/* fat: each dash and its copy 3 lower */
	di.DI_patt = patt;
	di.DI_pattIdx = 0;
	di.DI_pt1.P_x = 40;
	di.DI_pt2.P_x = 49;
	di.DI_pt1.P_y = di.DI_pt2.P_y = 50;
	CHECK(!Far(DR_VID_DASH_FILL, 0, 3, 0, &di));
	CHECK(Pixel(40, 50) == RED && Pixel(41, 53) == RED &&
	      Pixel(42, 51) == WHITE && Pixel(45, 53) == RED &&
	      Pixel(47, 50) == WHITE && Pixel(41, 54) == WHITE);
    }
    {
	static const byte rgb[4 * 3] = {
	    0xff, 0, 0, 0, 0xff, 0, 0, 0, 0xff, 0xff, 0xff, 0xff
	};
	PutBitsArgs pba;

	SetColor(BLUE);
	Rect(100, 60, 110, 75);
	memset(&pba, 0, sizeof(pba));
	pba.PBA_bm.B_width = 4;
	pba.PBA_bm.B_height = 1;
	pba.PBA_bm.B_type = BMF_24BIT;
	pba.PBA_data = rgb;
	pba.PBA_size = 12;
	memset(&r, 0, sizeof(r));
	r.DR_ax = 100;
	r.DR_bx = 60;
	r.DR_cx = 103;
	r.DR_dx = 63;
	r.DR_dsSi = &gs;
	r.DR_esDi = &win.w;
	r.DR_bpPtr = &pba;
	CHECK(!DriverCall(dis, DR_VID_PUTLINE, &r));
	CHECK(Pixel(100, 60) == RED && Pixel(101, 61) == Q(0x00ff00) &&
	      Pixel(102, 62) == BLUE && Pixel(103, 63) == WHITE &&
	      Pixel(101, 60) == BLUE);
	r.DR_ax = 100;				/* longer than the bitmap */
	r.DR_bx = 70;
	r.DR_cx = 109;
	r.DR_dx = 70;
	DriverCall(dis, DR_VID_PUTLINE, &r);
	CHECK(Pixel(103, 70) == WHITE && Pixel(104, 70) == BLUE);
	r.DR_ax = 103;				/* right to left, bottom up: */
	r.DR_bx = 72;				/* still from the left end */
	r.DR_cx = 100;
	r.DR_dx = 72;
	DriverCall(dis, DR_VID_PUTLINE, &r);
	CHECK(Pixel(100, 72) == RED && Pixel(103, 72) == WHITE);
	r.DR_ax = 108;
	r.DR_bx = 75;
	r.DR_cx = 108;
	r.DR_dx = 72;
	DriverCall(dis, DR_VID_PUTLINE, &r);
	CHECK(Pixel(108, 72) == RED && Pixel(108, 73) == Q(0x00ff00) &&
	      Pixel(108, 75) == WHITE);
    }

    /* the XOR region: a 10x10 square whose right edge (PARAM_2)
     * follows the pointer; drawing over it, taking it away */
    {
	static const word sq[] = {
	    0, 0, PARAM_2, 9,
	    (word) -1, EOREGREC,
	    9, 0, PARAM_2, EOREGREC,
	    EOREGREC
	};
	MemHandle mh = MemAlloc(sizeof(sq), HF_DYNAMIC, 0);
	VisXORParams xp;

	CHECK(mh != 0);
	memcpy(MemLock(mh), sq, sizeof(sq));
	MemUnlock(mh);
	SetMask(0, 0, 319, 199, TRUE);
	SetColor(WHITE);
	Rect(0, 0, 319, 199);
	Call(DR_VID_MOVEPTR, 100, 100);
	memset(&xp, 0, sizeof(xp));
	xp.VXP_cx = 9;
	xp.VXP_dx = 9;
	xp.VXP_mousePos.P_x = 100;
	xp.VXP_mousePos.P_y = 100;
	memset(&r, 0, sizeof(r));
	r.DR_ax = 50;
	r.DR_bx = 50;
	r.DR_dx = mh;
	r.DR_cx = 0;
	r.DR_si = VXF_CX_PARAM_FOLLOWS_MOUSE;
	r.DR_bpPtr = &xp;
	CHECK(!DriverCall(dis, DR_VID_SET_XOR, &r));
	CHECK(Pixel(50, 50) == 0 && Pixel(59, 59) == 0 &&
	      Pixel(60, 59) == WHITE && Pixel(50, 60) == WHITE);
	/* drawing under it: it stays inverted on top */
	SetColor(RED);
	Rect(55, 55, 70, 70);
	CHECK(Pixel(56, 56) == Q(0x00ffff) && Pixel(65, 65) == RED &&
	      Pixel(50, 50) == 0);
	/* the pointer moves 5 right: the right edge with it */
	Call(DR_VID_MOVEPTR, 105, 100);
	CHECK(Pixel(64, 50) == 0 && Pixel(50, 50) == 0 &&
	      Pixel(65, 50) == WHITE && Pixel(62, 56) == Q(0x00ffff));
	memset(&r, 0, sizeof(r));
	CHECK(!DriverCall(dis, DR_VID_CLEAR_XOR, &r));
	CHECK(r.DR_cx == 14 && r.DR_dx == 9 && r.DR_si == 50 &&
	      r.DR_di == 50);
	CHECK(Pixel(50, 50) == WHITE && Pixel(56, 56) == RED &&
	      Pixel(64, 50) == WHITE);
	MemFree(mh);
    }

#ifdef TEST_VGA
    /* SetDither: a grey of 128 is level 8 in all four planes, a
     * checkerboard of white and black; turned by the pattern position */
    gs.GS_mixMode = MM_COPY;
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY;
    SetColor(0x808080UL);
    gs.GS_areaAttr.CA_colorIndex = 7;
    gs.GS_areaAttr.CA_mapMode = CMT_DITHER;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == WHITE && Pixel(301, 100) == 0 &&
	  Pixel(300, 101) == 0 && Pixel(301, 101) == WHITE &&
	  Pixel(307, 103) == WHITE);
    win.w.W_pattPos = 1;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == 0 && Pixel(301, 100) == WHITE);
    win.w.W_pattPos = 0;
    /* AO_USE_INDEX: the index, not dithered */
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY | AO_USE_INDEX;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == 0xaaaaaaUL && Pixel(301, 100) == 0xaaaaaaUL);
    gs.GS_areaAttr.CA_mapMode = 0;
#endif
#ifdef TEST_VGA8
    /* SetDither: a grey of 128 is step 2 (66h) of the cube with 26 over
     * it: step 3 (99h) where the cutoff is below 26; turned by the
     * pattern position */
    gs.GS_mixMode = MM_COPY;
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY;
    SetColor(0x808080UL);
    gs.GS_areaAttr.CA_colorIndex = 7;
    gs.GS_areaAttr.CA_mapMode = CMT_DITHER;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == 0x999999UL && Pixel(301, 100) == 0x666666UL &&
	  Pixel(302, 100) == 0x999999UL && Pixel(300, 101) == 0x666666UL &&
	  Pixel(301, 101) == 0x999999UL);
    win.w.W_pattPos = 1;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == 0x666666UL && Pixel(301, 100) == 0x999999UL);
    win.w.W_pattPos = 0;
    gs.GS_areaAttr.CA_flags = AO_MASK_1 | AO_MASK_1_COPY | AO_USE_INDEX;
    CHECK(!Rect(300, 100, 307, 103));
    CHECK(Pixel(300, 100) == 0xaaaaaaUL && Pixel(301, 100) == 0xaaaaaaUL);
    gs.GS_areaAttr.CA_mapMode = 0;
#endif

    /* the palette */
    {
	RGBValue in[3] = { {1, 2, 3}, {4, 5, 6}, {7, 8, 9} }, out[3];
	memset(&r, 0, sizeof(r));
	r.DR_dsSi = in;
	r.DR_ax = 10;
	r.DR_cx = 3;
	CHECK(!DriverCall(dis, DR_VID_SET_PALETTE, &r));
	memset(out, 0, sizeof(out));
	r.DR_dsSi = out;
	CHECK(!DriverCall(dis, DR_VID_GET_PALETTE, &r));
	CHECK(!memcmp(in, out, sizeof(in)));
    }
    /* an escape: not supported */
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, VID_ESC_INVERT_SCREEN, &r) && r.DR_di == 0);
    /* the screen off and on again */
    Call(DR_VID_SCREEN_OFF, 0, 0);
    SetColor(BLUE);
    Rect(0, 0, 9, 9);
    Call(DR_VID_SCREEN_ON, 0, 0);
    CHECK(Pixel(5, 5) == BLUE);
    /* save under areas (vidcomUnder.c): the pixels of 0..9 saved */
    {
	static const word left[] = {	/* x 0..4 on lines 0..9 */
	    (word) -1, EOREGREC, 9, 0, 4, EOREGREC, EOREGREC
	};
	SetMask(0, 0, 50, 50, TRUE);
	SetColor(BLUE);
	CHECK(!Rect(0, 0, 9, 9));
	win.w.W_header.LMBH_handle = 0x1234;
	memset(&r, 0, sizeof(r));
	r.DR_ax = 0; r.DR_bx = 0; r.DR_cx = 9; r.DR_dx = 9;
	r.DR_esDi = &win.w;
	CHECK(!DriverCall(dis, DR_VID_SAVE_UNDER, &r) && r.DR_ax == 1);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 5; r.DR_bx = 5; r.DR_cx = 20; r.DR_dx = 20;
	CHECK(!DriverCall(dis, DR_VID_CHECK_UNDER, &r) && r.DR_ax == 1);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 10; r.DR_bx = 0; r.DR_cx = 20; r.DR_dx = 20;
	CHECK(!DriverCall(dis, DR_VID_CHECK_UNDER, &r) && r.DR_ax == 0);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 1;
	CHECK(!DriverCall(dis, DR_VID_INFO_UNDER, &r) && r.DR_ax == 0 &&
	      r.DR_cx == 9 && r.DR_dx == 9 && r.DR_di == 0x1234);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 10; r.DR_bx = 10;
	CHECK(!DriverCall(dis, DR_VID_REQUEST_UNDER, &r));	/* room */
	/* drawing to a window marked under it: the mark goes */
	win.w.W_savedUnderMask = 1;
	SetColor(RED);
	CHECK(!Rect(20, 20, 30, 30) && win.w.W_savedUnderMask == 1);
	CHECK(!Rect(0, 0, 9, 9) && win.w.W_savedUnderMask == 0);
	CHECK(Pixel(2, 2) == RED && Pixel(7, 7) == RED);
	/* restored within a region: the left half */
	memset(&r, 0, sizeof(r));
	r.DR_esDi = &win.w;
	r.DR_dsSi = (void *) left;
	CHECK(!DriverCall(dis, DR_VID_RESTORE_UNDER, &r));
	CHECK(Pixel(2, 2) == BLUE && Pixel(4, 9) == BLUE &&
	      Pixel(7, 7) == RED);
	memset(&r, 0, sizeof(r));
	r.DR_ax = 0; r.DR_bx = 0; r.DR_cx = 9; r.DR_dx = 9;
	CHECK(!DriverCall(dis, DR_VID_CHECK_UNDER, &r) && r.DR_ax == 0);
	/* saved and given up */
	memset(&r, 0, sizeof(r));
	r.DR_ax = 0x8000;
	win.w.W_winRect.R_right = 9;
	win.w.W_winRect.R_bottom = 9;
	r.DR_esDi = &win.w;
	CHECK(!DriverCall(dis, DR_VID_SAVE_UNDER, &r) && r.DR_ax == 1);
	memset(&r, 0, sizeof(r));
	r.DR_esDi = &win.w;
	CHECK(!DriverCall(dis, DR_VID_NUKE_UNDER, &r));
	memset(&r, 0, sizeof(r));
	r.DR_ax = 1;
	CHECK(!DriverCall(dis, DR_VID_INFO_UNDER, &r) && r.DR_di == 0);
    }

    GeodeFreeDriver(drv);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
