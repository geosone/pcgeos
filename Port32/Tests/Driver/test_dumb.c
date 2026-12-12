/*
 * test_dumb.c -- the monochrome video drivers (Driver/Video/Dumb:
 * DumbCom and a device part) in the C kernel, on the PC's video BIOS
 * and video memory (dos32).  Built for one driver:
 *   TEST_CGA	cga.geo, ctest driver.video.cga: 640x200, BIOS mode 6,
 *		two banks at B800h
 *   TEST_MCGA	mcga.geo, ctest driver.video.mcga: 640x480, mode 11h
 *   TEST_MEGA	mega.geo (VGAlike/MEGA), ctest driver.video.mega: EGA 640x350
 *		monochrome, mode 0Fh, plane 0 at A000h
 *
 * The test boots, loads the driver from SP_VIDEO_DRIVERS, sets the
 * device and draws with a Window and a GState of its own, reading the
 * screen's bits back from the video memory:
 *   - white and black: 1s and 0s; a grey: GrMapColorToGrey's pattern
 *     (the kernel's), inverted, turned by the window's pattern position;
 *   - the mix modes, a draw mask, the clipping to the screen;
 *   - DR_VID_GETPIXEL; a mono bitmap; a line;
 *   - the pointer drawn over the screen and taken away;
 *   - the palette of two entries; the screen off and on;
 *   - a save-under area put back (GetPixel and PutPixel agree);
 *   - the inverse device: white as 0s, black as 1s;
 *   - DR_EXIT: the text mode before back.
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <Internal/videoDr.h>
#include <Internal/window.h>
#include <Internal/gstate.h>

#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#if defined(TEST_CGA)
extern const unsigned char cga_geode[];
extern const unsigned long cga_geode_size;
#define DRIVER_GEODE	cga_geode
#define DRIVER_SIZE	cga_geode_size
#define DRIVER_NAME	"cga.geo"
#define DEVICE_NAME	"CGA: 640x200 Mono"
#define INVERSE_NAME	"CGA: 640x200 Inverse Mono"
#define SCR_W		640
#define SCR_H		200
#define SCR_BPL		80
#define SCR_BUF		0xb8000UL
#define SCR_BANKS	2
#define SCR_MODE	6
#elif defined(TEST_MCGA)
extern const unsigned char mcga_geode[];
extern const unsigned long mcga_geode_size;
#define DRIVER_GEODE	mcga_geode
#define DRIVER_SIZE	mcga_geode_size
#define DRIVER_NAME	"mcga.geo"
#define DEVICE_NAME	"IBM MCGA: 640x480 Mono"
#define INVERSE_NAME	"VGA: 640x480 Inverse Mono"
#define SCR_W		640
#define SCR_H		480
#define SCR_BPL		80
#define SCR_BUF		0xa0000UL
#define SCR_BANKS	1
#define SCR_MODE	0x11
#elif defined(TEST_MEGA)
extern const unsigned char mega_geode[];
extern const unsigned long mega_geode_size;
#define DRIVER_GEODE	mega_geode
#define DRIVER_SIZE	mega_geode_size
#define DRIVER_NAME	"mega.geo"
#define DEVICE_NAME	"EGA: 640x350 Mono"
#define INVERSE_NAME	"EGA: 640x350 Inverse Mono"
#define SCR_W		640
#define SCR_H		350
#define SCR_BPL		80
#define SCR_BUF		0xa0000UL
#define SCR_BANKS	1
#define SCR_MODE	0x0f
#define SCR_BPSCAN	320		/* as megaDevInfo.asm has it */
#define PTR_PLAIN			/* vgacomPointer.asm: not inverted */
#endif

#ifndef SCR_BPSCAN
#define SCR_BPSCAN	SCR_BPL
#endif

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static DriverInfoStruct *dis;
static union { Window w; byte b[2048]; } win;
static GState gs;
static const volatile byte *screen;
static int inverse;

#define WHITE	0xffffffUL
#define BLACK	0x000000UL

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

/* a byte of the screen: line y in its bank */
static byte Byte(int bx, int y)
{
    return screen[(y % SCR_BANKS) * 0x2000 + (y / SCR_BANKS) * SCR_BPL + bx];
}

static int Bit(int x, int y)
{
    return (Byte(x >> 3, y) >> (7 - (x & 7))) & 1;
}

/* the bit a color shows as: white 1, black 0 (the other way round on
 * the inverse device) */
static int W(void) { return !inverse; }
static int B(void) { return inverse; }

static void SetMask(sword l, sword t, sword r, sword b)
{
    win.w.W_maskRect.R_left = l;
    win.w.W_maskRect.R_top = t;
    win.w.W_maskRect.R_right = r;
    win.w.W_maskRect.R_bottom = b;
    win.w.W_grFlags = (WinGrFlags) (WGF_MASK_VALID | WGF_MASK_SIMPLE);
    win.w.W_clipRect.R_top = (sword) EOREGREC;
    win.w.W_clipRect.R_bottom = (sword) EOREGREC;
}

/* the color in RGB, dithered (CMT_DITHER), its index as GrSetColor's */
static void SetColor(unsigned long rgb)
{
    gs.GS_areaAttr.CA_colorRGB.RGB_red = (byte) (rgb >> 16);
    gs.GS_areaAttr.CA_colorRGB.RGB_green = (byte) (rgb >> 8);
    gs.GS_areaAttr.CA_colorRGB.RGB_blue = (byte) rgb;
    gs.GS_areaAttr.CA_colorIndex = rgb == WHITE ? C_WHITE :
				   rgb == BLACK ? C_BLACK : C_LIGHT_GRAY;
    gs.GS_areaAttr.CA_mapMode = CMT_DITHER;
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

static byte BiosMode(void)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = 0x0f00;
    ghal_dos_int(0x10, &r);
    return (byte) (r.eax & 0x7f);
}

static void SetDevice(const char *name)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_dsSi = (void *) name;
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r) && r.DR_ax == DP_PRESENT);
    CHECK(BiosMode() == SCR_MODE);
}

/* the drawing, on the device set */
static void Draw(void)
{
    const byte *grey;
    DriverRegs r;
    int x, y, ok;

    SetMask(0, 0, SCR_W - 1, SCR_H - 1);
    gs.GS_mixMode = MM_COPY;
    gs.GS_areaAttr.CA_flags = AO_MASK_1;
    win.w.W_pattPos = 0;

    /* white and black, clipped to the screen */
    SetColor(WHITE);
    CHECK(!Rect(-10, -10, SCR_W + 10, SCR_H + 10));
    CHECK(Byte(0, 0) == (inverse ? 0x00 : 0xff) &&
	  Byte(SCR_BPL - 1, SCR_H - 1) == Byte(0, 0) &&
	  Byte(5, 1) == Byte(0, 0));
    SetColor(BLACK);
    Rect(5, 5, 14, 9);
    CHECK(Bit(5, 5) == B() && Bit(14, 9) == B() && Bit(10, 6) == B());
    CHECK(Bit(4, 5) == W() && Bit(15, 5) == W() && Bit(5, 4) == W() &&
	  Bit(5, 10) == W());
    memset(&r, 0, sizeof(r));
    r.DR_ax = 5;
    r.DR_bx = 5;
    DriverCall(dis, DR_VID_GETPIXEL, &r);
    CHECK((r.DR_ax & 0xff) == 0 && r.DR_bx == 0);	/* black */
    memset(&r, 0, sizeof(r));
    r.DR_ax = 4;
    r.DR_bx = 5;
    DriverCall(dis, DR_VID_GETPIXEL, &r);
    CHECK((r.DR_ax & 0xff) == 0xff && r.DR_bx == 0xffff);

    /* a grey: the kernel's pattern, 1s black, turned by the position */
    SetColor(0x808080UL);
    grey = GrMapColorToGrey(&gs.GS_areaAttr);
    CHECK(grey[0] != 0 && grey[0] != 0xff);
    Rect(16, 16, 47, 31);
    for (ok = 1, y = 16; y < 32; y++)
	if (Byte(2, y) != (byte) (inverse ? grey[y & 7] : ~grey[y & 7]) ||
	    Byte(5, y) != Byte(2, y))
	    ok = 0;
    CHECK(ok);
    win.w.W_pattPos = 0x0301;			/* x 1, y 3 */
    Rect(16, 16, 47, 31);
    for (ok = 1, y = 16; y < 32; y++) {
	byte g = grey[(y - 3) & 7];

	g = (byte) ((g >> 1) | (g << 7));
	if (Byte(3, y) != (byte) (inverse ? g : ~g))
	    ok = 0;
    }
    CHECK(ok);
    win.w.W_pattPos = 0;

    /* the mix modes over white and black halves */
    for (y = 40; y < 48; y++) {
	SetColor(WHITE);
	Rect(0, y, 63, y);
	SetColor(BLACK);
	Rect(32, y, 63, y);
    }
    gs.GS_mixMode = MM_INVERT;
    Rect(0, 40, 63, 40);
    CHECK(Bit(0, 40) == B() && Bit(40, 40) == W());
    gs.GS_mixMode = MM_XOR;
    SetColor(WHITE);
    Rect(0, 41, 63, 41);
    CHECK(Bit(0, 41) == B() && Bit(40, 41) == W());
    SetColor(BLACK);
    Rect(0, 42, 63, 42);			/* XOR black: nothing */
    CHECK(Bit(0, 42) == W() && Bit(40, 42) == B());
    gs.GS_mixMode = MM_CLEAR;
    Rect(0, 43, 63, 43);
    CHECK(Bit(0, 43) == W() && Bit(40, 43) == W());
    gs.GS_mixMode = MM_SET;
    Rect(0, 44, 63, 44);
    CHECK(Bit(0, 44) == B() && Bit(40, 44) == B());
    gs.GS_mixMode = MM_NOP;
    Rect(0, 45, 63, 45);
    CHECK(Bit(0, 45) == W() && Bit(40, 45) == B());
    gs.GS_mixMode = MM_COPY;

    /* a draw mask: every other pixel */
    SetColor(WHITE);
    Rect(0, 50, 63, 57);
    memset(gs.GS_areaAttr.CA_mask, 0xaa, sizeof(gs.GS_areaAttr.CA_mask));
    gs.GS_areaAttr.CA_maskType = SDM_CUSTOM;
    gs.GS_areaAttr.CA_flags = 0;
    SetColor(BLACK);
    Rect(0, 50, 63, 57);
    CHECK(Bit(0, 50) == B() && Bit(1, 50) == W() && Bit(62, 57) == B() &&
	  Bit(63, 57) == W());
    gs.GS_areaAttr.CA_flags = AO_MASK_1;

    /* a line, a mono bitmap (1s black, 0s white) */
    SetColor(WHITE);
    Rect(0, 60, 99, 79);
    SetColor(BLACK);
    CHECK(!Line(10, 60, 30, 60));
    CHECK(Bit(10, 60) == B() && Bit(30, 60) == B() && Bit(31, 60) == W());
    {
	static const byte mono[2] = { 0xa0, 0x50 };	/* 4 x 2 */
	PutBitsArgs pba;

	memset(&pba, 0, sizeof(pba));
	pba.PBA_bm.B_width = 4;
	pba.PBA_bm.B_height = 2;
	pba.PBA_bm.B_type = BMF_MONO;
	pba.PBA_data = mono;
	pba.PBA_size = 1;
	CHECK(!PutBits(10, 70, &pba));
	CHECK(Bit(10, 70) == B() && Bit(11, 70) == W() &&
	      Bit(12, 70) == B() && Bit(11, 71) == B() &&
	      Bit(10, 71) == W() && Bit(14, 70) == W());
    }

    /* the pointer: drawn over the screen, the screen back after */
    SetColor(BLACK);
    Rect(96, 96, 127, 127);
    Call(DR_VID_MOVEPTR, 100, 100);
    CHECK(Bit(100, 100) == B());		/* hidden at first */
    Call(DR_VID_SHOWPTR, 0, 0);
#ifdef PTR_PLAIN
    /* the pointer's bits as on the normal device */
    CHECK(Bit(100, 100) == 1 && Bit(101, 101) == 0 && Bit(115, 115) == 1);
#else
    CHECK(Bit(100, 100) == W() && Bit(101, 101) == B() &&
	  Bit(115, 115) == W());		/* pBasic: the edge white */
#endif
    Call(DR_VID_HIDEPTR, 0, 0);
    for (ok = 1, y = 100; y < 116; y++)
	for (x = 100; x < 116; x++)
	    if (Bit(x, y) != B())
		ok = 0;
    CHECK(ok);

    /* the palette: two entries, 0 white and 1 black */
    {
	RGBValue out[4];

	memset(out, 0x55, sizeof(out));
	memset(&r, 0, sizeof(r));
	r.DR_dsSi = out;
	r.DR_ax = 0;
	r.DR_cx = 4;
	CHECK(!DriverCall(dis, DR_VID_GET_PALETTE, &r));
	CHECK(out[0].RGB_red == 0xff && out[1].RGB_blue == 0 &&
	      out[2].RGB_red == 0x55);
    }

    /* the screen off and on, the drawing going on meanwhile */
    Call(DR_VID_SCREEN_OFF, 0, 0);
    SetColor(WHITE);
    Rect(0, 0, 9, 9);
    Call(DR_VID_SCREEN_ON, 0, 0);
    CHECK(Bit(5, 5) == W());

    /* a save-under area: what was there comes back */
    SetColor(BLACK);
    Rect(200, 100, 209, 109);
    SetColor(0x808080UL);
    Rect(200, 100, 204, 109);
    {
	byte before[10];

	for (y = 0; y < 10; y++)
	    before[y] = Byte(25, 100 + y);
	win.w.W_header.LMBH_handle = 0x1234;
	memset(&r, 0, sizeof(r));
	r.DR_ax = 200; r.DR_bx = 100; r.DR_cx = 209; r.DR_dx = 109;
	r.DR_esDi = &win.w;
	CHECK(!DriverCall(dis, DR_VID_SAVE_UNDER, &r) && r.DR_ax == 1);
	SetColor(WHITE);
	Rect(150, 150, 151, 151);		/* elsewhere */
	win.w.W_savedUnderMask = 1;
	Rect(200, 100, 209, 109);
	memset(&r, 0, sizeof(r));
	r.DR_esDi = &win.w;
	r.DR_dsSi = NULL;
	CHECK(!DriverCall(dis, DR_VID_RESTORE_UNDER, &r));
	for (ok = 1, y = 0; y < 10; y++)
	    if (Byte(25, 100 + y) != before[y])
		ok = 0;
	CHECK(ok);
	memset(&r, 0, sizeof(r));
	r.DR_esDi = &win.w;
	DriverCall(dis, DR_VID_NUKE_UNDER, &r);
	win.w.W_savedUnderMask = 0;
    }
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    VideoDriverInfo *vdi;
    DriverRegs r;
    byte textMode;
    void *p;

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
    textMode = BiosMode();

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
    memset(&r, 0, sizeof(r));
    CHECK(DriverCall(dis, DR_VID_INFO, &r));	/* no device yet */
    r.DR_dsSi = "No Such Device";
    CHECK(!DriverCall(dis, DRE_TEST_DEVICE, &r) &&
	  r.DR_ax == DP_INVALID_DEVICE);

    SetDevice(DEVICE_NAME);
    CHECK(vdi->VDI_device == 0 && vdi->VDI_bmFormat == BMF_MONO &&
	  vdi->VDI_nColors == 1 && vdi->VDI_pageW == SCR_W &&
	  vdi->VDI_pageH == SCR_H && vdi->VDI_bpScan == SCR_BPSCAN);
    CHECK(ghal_phys_map(SCR_BUF, 0x10000, &p) == GHAL_OK);
    screen = p;
    win.w.W_maskReg = 0;
    gs.GS_header.LMBH_handle = 0x1230;
    Draw();

    /* the inverse device */
    inverse = 1;
    SetDevice(INVERSE_NAME);
    CHECK(vdi->VDI_device != 0);
    Draw();

    /* DR_EXIT: the mode before */
    GeodeFreeDriver(drv);
    CHECK(BiosMode() == textMode);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
