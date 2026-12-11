/*
 * test_kernel_draw.c -- drawing through the window system to the C
 * host video driver (Library/Kernel/Graphics: graphicsOutput.c,
 * graphicsLine.c, graphicsUtils.c; Library/Kernel/Win).
 *
 * The test boots, loads hostvid.geo, sets a 320x200 device, opens a
 * root window on it and windows on the root, and reads the pixels back
 * from the display (ghal_display_read_back):
 *   - the windows' backgrounds (the washes when they open);
 *   - GrFillRect with the imaging conventions (right and bottom not
 *     filled), clipped to the window, in front windows' areas not drawn;
 *   - a translated and a scaled GState, a rotated rectangle (polygon);
 *   - GrDrawRect, GrDrawLine with butt and square ends, horizontal and
 *     vertical lines, GrDrawLineTo from the pen, GrDrawPoint;
 *   - filled polygons by both rules, GrTestPointInPolygon, polylines,
 *     polygon outlines, a brushed polyline;
 *   - ellipses filled and outlined, rotated, fat, and round line ends;
 *   - arcs: a pie, open and chord outlines, 3-point arcs, an arc from
 *     the pen;
 *   - rounded rectangles filled, drawn and from the pen;
 *   - a pie through a mirroring matrix;
 *   - regions, with a parameter; the window's and the mask's bounds,
 *     GrTestRectInMask, GrInvalRect (rotated too), GrInvalRectDWord;
 *   - bitmaps: monochrome drawn and filled, 24 bits, PackBits, LZG, a
 *     complex one with a palette in two slices; GrDrawImage 4 by 4,
 *     with a border; scaled twice, half,
 *     mirrored in x and y, at 144 dpi, and rotated; huge bitmaps
 *     (a slice per block of the huge array), scaled, and PackBits;
 *   - bitmaps to draw into (the memory video driver vidmem.geo): 24
 *     bits, 4 bits, monochrome with a mask, GrGetPoint, the
 *     resolution; drawn on the screen; compacted and uncompacted;
 *     GrGetBitmap; bitmaps of more colors converted (24 and 8 bits to
 *     4, 24 bits to monochrome with the grey dither);
 *   - GrBitBlt: copy, move, clear, and from a source partly hidden;
 *   - WinScroll: the screen and the document moved, the rest washed;
 *   - fat lines: butt and square ends, mitered joins;
 *   - dashes on a line and along a polyline;
 *   - graphics strings: recorded (the DOS16 bytes), played, in parts,
 *     from memory, copied into a huge array and a file, parsed;
 *   - paths: filled, combined (union, intersection), stroked, bounds,
 *     filled from a graphics string; asked about (point, region, as a
 *     graphics string); text in a path (a TrueType outline); clip
 *     rectangles and clip paths, the clip region;
 *   - patterns: system and custom hatches, a tiled bitmap, in a path,
 *     text in a hatch;
 *   - a masked window: drawn through a checker, its mask washed black;
 *   - bitmaps in paths;
 *   - the bounds of graphics strings;
 *   - save under areas: restored, exposed when drawn under, given up;
 *   - an update: only the update region drawn;
 *   - text bounds (GrGetTextBounds) from the TrueType metrics and of a
 *     bitmap font, GrGetCharInfo, GrGetInfo, GrGetGStringHandle,
 *     right to left text (GrSetTextDirection, in a graphics string
 *     too), exclusive access to the video driver, GrSetVMFile;
 *   - a window moved away: what it covered washed with the root's
 *     background.
 */
#include "kernelC.h"
#include "ghal.h"
#include "Win/winInt.h"
#include <file.h>
#include <vm.h>
#include <hugearr.h>
#include <gstring.h>
#include <object.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

extern const unsigned char hostvid_geode[];
extern const unsigned long hostvid_geode_size;
extern const unsigned char vidmem_geode[];
extern const unsigned long vidmem_geode_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char truetype_geode[];
extern const unsigned long truetype_geode_size;
extern const unsigned char cooper_ttf[];
extern const unsigned long cooper_ttf_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

#define GREY	0x808080UL
#define WHITE	0xffffffUL
#define RED	0xff0000UL
#define GREEN	0x00ff00UL
#define BLUE	0x0000ffUL
#define BLACK	0x000000UL
#define MONO_BLACK 0x01000000UL	/* GrGetPoint: black, the bit 1 in ah */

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

/* GrGetGStringBoundsDWord of a chunk graphics string */
static void GSBounds(MemHandle blk, word ch, GStateHandle gstate,
		     GSControl flags, RectDWord *rd)
{
    GStateHandle ld = GrLoadGString(blk, GST_CHUNK, ch);

    GrGetGStringBoundsDWord(ld, gstate, flags, rd);
    GrDestroyGString(ld, 0, GSKT_LEAVE_DATA);
}

#define RD_IS(rd, l, t, r, b) ((rd).RD_left == (l) && (rd).RD_top == (t) && \
			       (rd).RD_right == (r) && (rd).RD_bottom == (b))

static unsigned long Pixel(int x, int y)
{
    return ghal_display_read_back(x, y) & 0xffffff;
}

static void SetCol(GStateHandle g, unsigned long rgb)
{
    GrSetAreaColor(g, CF_RGB, (word) (rgb >> 16), (word) ((rgb >> 8) & 0xff),
		   (word) (rgb & 0xff));
    GrSetLineColor(g, CF_RGB, (word) (rgb >> 16), (word) ((rgb >> 8) & 0xff),
		   (word) (rgb & 0xff));
}

static WindowHandle Open(Handle parent, word flags, unsigned long rgb,
			 sword l, sword t, sword r, sword b)
{
    return WinOpen(parent, 0, 0, WCF_RGB | WCF_PLAIN, (word) (rgb >> 16),
		   (word) ((rgb >> 8) & 0xff), (word) (rgb & 0xff), flags, 0,
		   0, NULL, (word) l, (word) t, (word) r, (word) b);
}

static Bitmap *nextSlice;
static FontID ttFont = FID_INVALID;	/* Cooper Black */

/* GrParseGString: count the output elements, go on */
static int nOutput;

/* GrDrawTextField: "Hi" black, then "H" red and underlined */
static int fieldCalls, fieldFirsts;
static word FieldStyle(GDF_vars *v, TextAttr *ta, word offset,
		       Boolean first, const char **text)
{
    static const char field[] = "HiH";
    Boolean red = (Boolean) (offset >= 2);

    (void) v;
    fieldCalls++;
    fieldFirsts += first != 0;
    ta->TA_color.CQ_info = CF_RGB;
    ta->TA_color.CQ_redOrIndex = (byte) (red ? 0xff : 0);
    ta->TA_mask = SDM_100;
    ta->TA_styleSet = (TextStyle) (red ? TS_UNDERLINE : 0);
    ta->TA_styleClear = (TextStyle) (red ? 0 : TS_UNDERLINE);
    ta->TA_modeClear = TM_DRAW_BASE;
    ta->TA_font = FID_BERKELEY;
    ta->TA_size.WBF_int = 10;
    ta->TA_fontWeight = FW_NORMAL;
    ta->TA_fontWidth = FWI_MEDIUM;
    *text = field + offset;
    return (word) (red ? 1 : 2);
}

static void FieldVars(GDF_vars *v, sword x, word limit, HyphenFlags flags)
{
    memset(v, 0, sizeof(*v));
    v->GDFV_saved.GDFS_nChars = 3;
    v->GDFV_saved.GDFS_drawPos.PWBF_x.WBF_int = x;
    v->GDFV_saved.GDFS_drawPos.PWBF_y.WBF_int = 5;
    v->GDFV_saved.GDFS_limit = limit;
    v->GDFV_saved.GDFS_flags = flags;
    v->GDFV_styleCallback = FieldStyle;
}
/* GrTextObjCalc, GrTextPosition: one run of Berkeley 10 */
static const char *calcText;
static int calcHeights;
static word CalcStyle(TextMetricStyles *tms, word offset, const char **text)
{
    TextAttr *ta = &tms->TMS_textAttr;

    ta->TA_font = FID_BERKELEY;
    ta->TA_size.WBF_int = 10;
    ta->TA_size.WBF_frac = 0;
    ta->TA_styleSet = 0;
    ta->TA_trackKern = 0;
    ta->TA_fontWeight = FW_NORMAL;
    ta->TA_fontWidth = FWI_MEDIUM;
    *text = calcText + offset;
    return (word) (strlen(calcText) + 1 - offset);
}

static void CalcHeight(TOC_vars *v, WBFixed height)
{
    (void) v;
    (void) height;
    calcHeights++;
}

static void CalcField(GStateHandle g, TOC_vars *v, const char *text,
		      sword area, TOCFlags flags)
{
    memset(v, 0, sizeof(*v));
    calcText = text;
    v->TOCV_int.TOCI_style.TMS_styleCallBack = CalcStyle;
    v->TOCV_ext.TOCE_heightCallback = CalcHeight;
    v->TOCV_ext.TOCE_areaToFill = area;
    v->TOCV_ext.TOCE_flags = flags;
    v->TOCV_ext.TOCE_otherFlags = TOCOF_IS_FIRST_FIELD;
    GrTextObjCalc(g, v);
}

static Boolean CountOutput(void *element)
{
    (void) element;
    nOutput++;
    return FALSE;
}

/* a bitmap callback: the next slice once */
static Bitmap *NextSlice(Bitmap *bm)
{
    Bitmap *n = nextSlice;

    (void) bm;
    nextSlice = NULL;
    return n;
}

/* a huge bitmap (an EditableBitmap's header): 24 bits, w x h, scan
 * line r of color HugeRow(r) */
static unsigned long HugeRow(word r)
{
    return ((unsigned long) (r * 6) << 16) | 0x4000 | (word) (0xff - r * 6);
}

static VMBlockHandle HugeBitmap(VMFileHandle vm, word w, word h)
{
    VMBlockHandle ha = HugeArrayCreate(vm, (word) (w * 3),
				       sizeof(HugeArrayDirectory) +
				       sizeof(CBitmap));
    CBitmap *c;
    void *dir;
    byte line[3 * 100];
    word r, x;

    HugeArrayLockDir(vm, ha, &dir);
    c = (CBitmap *) ((byte *) dir + sizeof(HugeArrayDirectory));
    memset(c, 0, sizeof(*c));
    c->CB_simple.B_width = w;
    c->CB_simple.B_height = h;
    c->CB_simple.B_compact = BMC_UNCOMPACTED;
    c->CB_simple.B_type = BMF_24BIT | BMT_COMPLEX;
    c->CB_numScans = h;
    c->CB_xres = c->CB_yres = 72;
    HugeArrayDirty(dir);
    HugeArrayUnlockDir(dir);
    for (r = 0; r < h; r++) {
	unsigned long col = HugeRow(r);
	for (x = 0; x < w; x++) {
	    line[3 * x] = (byte) (col >> 16);
	    line[3 * x + 1] = (byte) (col >> 8);
	    line[3 * x + 2] = (byte) col;
	}
	HugeArrayAppend(vm, ha, 1, line);
    }
    return ha;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverInfoStruct *dis;
    DriverRegs r;
    WindowHandle root, a, b;
    GStateHandle g;
    int i, bad;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GDRTOP");
    } else
	strcpy(top, "GDRTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/FONT/TTF", NULL, 0);
    Put("USERDATA/FONT/TTF/cooper.ttf", cooper_ttf, cooper_ttf_size);
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    drv = GeodeUseDriver("hostvid.geo", VIDEO_PROTO_MAJOR,
			 VIDEO_PROTO_MINOR, &e);
    CHECK(drv != 0);
    if (!drv)
	return 1;
    dis = GeodeInfoDriver(drv);
    memset(&r, 0, sizeof(r));
    r.DR_dsSi = "Host Display: 320x200";
    CHECK(!DriverCall(dis, DRE_SET_DEVICE, &r));

    /* the root: grey; A: white at 20,20 - 119,99; B: blue at 100,60 -
     * 179,139 in front of A */
    root = Open(drv, WPF_ROOT, GREY, 0, 0, 319, 199);
    CHECK(Pixel(0, 0) == GREY && Pixel(319, 199) == GREY);
    a = Open(root, 0, WHITE, 20, 20, 119, 99);
    CHECK(Pixel(20, 20) == WHITE && Pixel(119, 99) == WHITE &&
	  Pixel(19, 20) == GREY && Pixel(120, 99) == GREY);
    b = Open(root, 0, BLUE, 100, 60, 179, 139);
    CHECK(Pixel(110, 70) == BLUE && Pixel(99, 70) == WHITE);

    /* rectangles in A: window coordinates, right and bottom not
     * filled, clipped to what of A is visible */
    g = GrCreateState(a);
    SetCol(g, RED);
    GrFillRect(g, 10, 10, 20, 15);
    CHECK(Pixel(30, 30) == RED && Pixel(39, 34) == RED &&
	  Pixel(40, 34) == WHITE && Pixel(39, 35) == WHITE &&
	  Pixel(29, 30) == WHITE);
    GrFillRect(g, 50, 30, 200, 300);	/* past A, under B */
    CHECK(Pixel(70, 50) == RED && Pixel(99, 99) == RED &&
	  Pixel(119, 50) == RED && Pixel(120, 50) == GREY &&
	  Pixel(110, 70) == BLUE && Pixel(70, 100) == GREY);
    GrFillRect(g, 5, 5, 5, 5);		/* a point stays a point */
    CHECK(Pixel(25, 25) == RED && Pixel(26, 25) == WHITE);

    /* translated by 10, 5 and scaled by 2 */
    SetCol(g, GREEN);
    GrApplyTranslation(g, 10L << 16, 5L << 16);
    GrApplyScale(g, 2L << 16, 2L << 16);
    GrFillRect(g, 0, 0, 3, 2);		/* scaled, then moved: 30,25 - 35,28 */
    CHECK(Pixel(30, 25) == GREEN && Pixel(35, 28) == GREEN &&
	  Pixel(36, 28) == WHITE && Pixel(35, 29) == WHITE);
    GrSetNullTransform(g);

    /* rotated by 90 degrees: a polygon; first one wholly above A (all
     * clipped), then one inside */
    SetCol(g, BLACK);
    GrApplyTranslation(g, 80L << 16, 0);
    GrApplyRotation(g, 90L << 16);
    GrFillRect(g, 10, 10, 20, 30);	/* x' = 80 + y, y' = -x */
    GrSetNullTransform(g);
    GrApplyTranslation(g, 10L << 16, 80L << 16);
    GrApplyRotation(g, 90L << 16);
    GrFillRect(g, 10, 10, 20, 30);	/* x' = 10 + y, y' = 80 - x */
    GrSetNullTransform(g);
    CHECK(Pixel(20 + 20, 20 + 65) == BLACK &&
	  Pixel(20 + 35, 20 + 65) == BLACK &&
	  Pixel(20 + 45, 20 + 65) != BLACK);

    /* frames and lines */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);	/* clear A to blue */
    SetCol(g, WHITE);
    GrDrawRect(g, 2, 2, 10, 8);		/* square ends: all corners */
    CHECK(Pixel(22, 22) == WHITE && Pixel(30, 22) == WHITE &&
	  Pixel(22, 28) == WHITE && Pixel(30, 28) == WHITE &&
	  Pixel(26, 25) == BLUE && Pixel(31, 22) == BLUE);
    GrDrawLine(g, 40, 10, 50, 10);	/* butt: the last pixel left out */
    CHECK(Pixel(60, 30) == WHITE && Pixel(69, 30) == WHITE &&
	  Pixel(70, 30) == BLUE);
    GrSetLineEnd(g, LE_SQUARECAP);
    GrDrawLine(g, 40, 12, 50, 12);
    CHECK(Pixel(70, 32) == WHITE);
    GrDrawVLine(g, 60, 5, 15);
    CHECK(Pixel(80, 25) == WHITE && Pixel(80, 35) == WHITE &&
	  Pixel(80, 36) == BLUE);
    GrDrawLine(g, 10, 20, 30, 40);	/* 45 degrees */
    for (i = 0, bad = 0; i <= 20; i++)
	if (Pixel(30 + i, 40 + i) != WHITE)
	    bad++;
    CHECK(bad == 0 && Pixel(31, 40) == BLUE);
    GrMoveTo(g, 10, 50);
    GrDrawLineTo(g, 20, 50);
    CHECK(Pixel(30, 70) == WHITE && Pixel(40, 70) == WHITE &&
	  GrGetCurPos(g) == ((50UL << 16) | 20));
    GrDrawHLineTo(g, 25);
    CHECK(Pixel(45, 70) == WHITE);
    GrDrawPoint(g, 70, 70);
    CHECK(Pixel(90, 90) == WHITE && Pixel(91, 90) == BLUE &&
	  Pixel(90, 91) == BLUE);

    /* polygons: the outline's pixels and the inside */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, RED);
    {
	static Point tri[] = { {0, 0}, {20, 0}, {0, 20} };
	static Point sq[] = { {30, 0}, {40, 0}, {40, 10}, {30, 10} };
	static Point star[] = { {20, 30}, {32, 68}, {1, 44}, {39, 44},
				{8, 68} };

	GrFillPolygon(g, ODD_EVEN, tri, 3);
	CHECK(Pixel(20, 20) == RED && Pixel(40, 20) == RED &&
	      Pixel(20, 40) == RED && Pixel(25, 25) == RED &&
	      Pixel(30, 30) == RED && Pixel(41, 20) == BLUE &&
	      Pixel(35, 35) == BLUE);
	GrFillPolygon(g, ODD_EVEN, sq, 4);	/* both ends filled */
	CHECK(Pixel(50, 20) == RED && Pixel(60, 30) == RED &&
	      Pixel(61, 30) == BLUE && Pixel(60, 31) == BLUE &&
	      Pixel(49, 25) == BLUE);
	GrFillPolygon(g, ODD_EVEN, star, 5);	/* the middle is out */
	CHECK(Pixel(20 + 20, 20 + 52) == BLUE &&
	      Pixel(20 + 20, 20 + 34) == RED &&
	      Pixel(20 + 5, 20 + 45) == RED);
	CHECK(!GrTestPointInPolygon(g, ODD_EVEN, star, 5, 20, 52) &&
	      GrTestPointInPolygon(g, WINDING, star, 5, 20, 52) &&
	      GrTestPointInPolygon(g, ODD_EVEN, star, 5, 20, 34) &&
	      !GrTestPointInPolygon(g, WINDING, star, 5, 60, 52));
	GrFillPolygon(g, WINDING, star, 5);	/* the middle is in */
	CHECK(Pixel(20 + 20, 20 + 52) == RED);

	/* outlines: open and closed */
	SetCol(g, BLUE);
	GrFillRect(g, 0, 0, 100, 100);
	SetCol(g, WHITE);
	GrDrawPolyline(g, sq, 4);
	CHECK(Pixel(50, 20) == WHITE && Pixel(60, 25) == WHITE &&
	      Pixel(55, 30) == WHITE && Pixel(50, 25) == BLUE &&
	      Pixel(55, 25) == BLUE &&
	      GrGetCurPos(g) == ((10UL << 16) | 30));
	GrDrawPolygon(g, tri, 3);
	CHECK(Pixel(30, 20) == WHITE && Pixel(20, 30) == WHITE &&
	      Pixel(30, 30) == WHITE && Pixel(25, 25) == BLUE &&
	      GrGetCurPos(g) == 0);
	GrBrushPolyline(g, star, 2, 3, 2);	/* 3 wide, 2 high */
	CHECK(Pixel(40, 50) == WHITE && Pixel(42, 51) == WHITE &&
	      Pixel(43, 50) == BLUE && Pixel(40, 49) == BLUE &&
	      Pixel(39, 50) == BLUE);
    }

    /* fat lines */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrSetLineWidth(g, 5L << 16);
    GrSetLineEnd(g, LE_BUTTCAP);
    GrDrawLine(g, 10, 10, 40, 10);	/* 5 high, both ends in */
    CHECK(Pixel(30, 28) == WHITE && Pixel(60, 32) == WHITE &&
	  Pixel(29, 30) == BLUE && Pixel(61, 30) == BLUE &&
	  Pixel(45, 27) == BLUE && Pixel(45, 33) == BLUE);
    {
	static Point zig[] = { {10, 30}, {40, 30}, {25, 60}, {60, 45} };

	GrSetLineJoin(g, LJ_MITERED);
	GrDrawPolyline(g, zig, 4);
	CHECK(Pixel(30, 48) == WHITE && Pixel(30, 52) == WHITE);
	CHECK(Pixel(30, 47) == BLUE && Pixel(30, 53) == BLUE);
	CHECK(Pixel(41, 84) == WHITE && Pixel(41, 85) == BLUE &&
	      Pixel(40, 84) == BLUE);	/* the mitered tip */
	GrSetLineEnd(g, LE_SQUARECAP);
	GrSetLineJoin(g, LJ_BEVELED);
	GrDrawLine(g, 60, 5, 80, 25);	/* square ends: further */
	CHECK(Pixel(100, 45) == WHITE && Pixel(99, 46) == WHITE &&
	      Pixel(80, 22) == WHITE && Pixel(84, 34) == BLUE);
	GrSetLineWidth(g, 1L << 16);
	GrSetLineEnd(g, LE_BUTTCAP);
    }

    /* dashes: a line through the driver, a polyline cut here */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrSetLineStyle(g, LS_DASHED, 0, NULL, 0);
    GrDrawLine(g, 10, 50, 50, 50);
    CHECK(Pixel(30, 70) == WHITE && Pixel(33, 70) == WHITE &&
	  Pixel(34, 70) == BLUE && Pixel(37, 70) == BLUE &&
	  Pixel(38, 70) == WHITE);
    {
	static Point bend[] = { {10, 70}, {40, 70}, {40, 78} };

	GrDrawPolyline(g, bend, 3);
	CHECK(Pixel(30, 90) == WHITE && Pixel(33, 90) == WHITE &&
	      Pixel(34, 90) == BLUE && Pixel(37, 90) == BLUE &&
	      Pixel(38, 90) == WHITE && Pixel(60, 90) == BLUE &&
	      Pixel(60, 91) == BLUE && Pixel(60, 92) == WHITE &&
	      Pixel(60, 95) == WHITE && Pixel(60, 96) == BLUE);
    }
    GrSetLineStyle(g, LS_SOLID, 0, NULL, 0);

    /* ellipses */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrFillEllipse(g, 10, 10, 30, 24);
    GrDrawEllipse(g, 40, 10, 60, 24);
    GrFillEllipse(g, 10, 40, 13, 50);
    GrSetLineWidth(g, 5L << 16);
    GrSetLineEnd(g, LE_ROUNDCAP);
    GrDrawLine(g, 50, 50, 70, 50);
    GrSetLineWidth(g, 1L << 16);
    GrSetLineEnd(g, LE_BUTTCAP);
    CHECK(Pixel(40, 37) == WHITE && Pixel(30, 37) == WHITE &&
	  Pixel(29, 37) == BLUE && Pixel(50, 37) == WHITE &&
	  Pixel(51, 37) == BLUE && Pixel(38, 30) == WHITE &&
	  Pixel(37, 30) == BLUE && Pixel(40, 29) == BLUE &&
	  Pixel(40, 44) == WHITE && Pixel(40, 45) == BLUE &&
	  Pixel(31, 31) == BLUE);
    CHECK(Pixel(70, 37) == BLUE && Pixel(60, 37) == WHITE &&
	  Pixel(61, 37) == BLUE && Pixel(80, 37) == WHITE &&
	  Pixel(70, 30) == WHITE && Pixel(70, 44) == WHITE);
    CHECK(Pixel(68, 70) == WHITE && Pixel(67, 70) == BLUE &&	/* round */
	  Pixel(92, 70) == WHITE && Pixel(93, 70) == BLUE);

    /* rotated by 45 degrees, filled and a fat outline */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrApplyTranslation(g, 25L << 16, 40L << 16);
    GrApplyRotation(g, 45L << 16);
    GrFillEllipse(g, -20, -8, 20, 8);
    GrSetNullTransform(g);
    GrSetLineWidth(g, 3L << 16);
    GrDrawEllipse(g, 55, 20, 90, 60);
    GrSetLineWidth(g, 1L << 16);
    CHECK(Pixel(45, 60) == WHITE && Pixel(58, 47) == WHITE &&
	  Pixel(53, 68) == BLUE && Pixel(37, 52) == BLUE);
    CHECK(Pixel(92, 39) == WHITE && Pixel(92, 41) == WHITE &&
	  Pixel(92, 38) == BLUE && Pixel(92, 42) == BLUE &&
	  Pixel(75, 60) == WHITE && Pixel(73, 60) == BLUE &&
	  Pixel(77, 60) == BLUE);

    /* arcs */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrFillArc(g, 5, 5, 35, 35, 0, 90, ACT_PIE);
    GrDrawArc(g, 40, 5, 70, 35, 0, 180, ACT_OPEN);
    GrDrawArc(g, 40, 15, 70, 45, 180, 270, ACT_CHORD);
    {
	ThreePointArcParams tp;
	memset(&tp, 0, sizeof(tp));
	tp.TPAP_close = ACT_PIE;
	tp.TPAP_point1.PF_x.WWF_int = 5;  tp.TPAP_point1.PF_y.WWF_int = 55;
	tp.TPAP_point2.PF_x.WWF_int = 20; tp.TPAP_point2.PF_y.WWF_int = 40;
	tp.TPAP_point3.PF_x.WWF_int = 35; tp.TPAP_point3.PF_y.WWF_int = 55;
	GrFillArc3Point(g, &tp);
	tp.TPAP_close = ACT_OPEN;
	tp.TPAP_point1.PF_x.WWF_int = 45; tp.TPAP_point1.PF_y.WWF_int = 55;
	tp.TPAP_point2.PF_x.WWF_int = 60; tp.TPAP_point2.PF_y.WWF_int = 70;
	tp.TPAP_point3.PF_x.WWF_int = 75; tp.TPAP_point3.PF_y.WWF_int = 55;
	GrDrawArc3Point(g, &tp);
    }
    CHECK(GrGetCurPos(g) == ((55UL << 16) | 45));	/* point 1, open */
    {
	ThreePointArcToParams tt;
	memset(&tt, 0, sizeof(tt));
	tt.TPATP_close = ACT_OPEN;
	tt.TPATP_point2.PF_x.WWF_int = 90; tt.TPATP_point2.PF_y.WWF_int = 20;
	tt.TPATP_point3.PF_x.WWF_int = 80; tt.TPATP_point3.PF_y.WWF_int = 30;
	GrMoveTo(g, 80, 10);
	GrDrawArc3PointTo(g, &tt);
	CHECK(GrGetCurPos(g) == ((30UL << 16) | 80));
    }
    CHECK(Pixel(45, 35) == WHITE && Pixel(40, 25) == WHITE &&	/* pie */
	  Pixel(39, 35) == BLUE && Pixel(45, 41) == BLUE &&
	  Pixel(54, 27) == BLUE);
    CHECK(Pixel(75, 25) == WHITE && Pixel(60, 40) == WHITE &&	/* open */
	  Pixel(90, 40) == WHITE && Pixel(75, 30) == BLUE &&
	  Pixel(75, 40) == BLUE);
    CHECK(Pixel(70, 60) == WHITE && Pixel(64, 60) == WHITE &&	/* chord */
	  Pixel(67, 60) == BLUE);
    CHECK(Pixel(40, 70) == WHITE && Pixel(25, 75) == WHITE &&	/* 3 points */
	  Pixel(40, 59) == BLUE && Pixel(40, 76) == BLUE);
    CHECK(Pixel(80, 90) == WHITE && Pixel(65, 75) == WHITE &&
	  Pixel(95, 75) == WHITE && Pixel(80, 85) == BLUE &&
	  Pixel(80, 75) == BLUE);
    CHECK(Pixel(110, 40) == WHITE && Pixel(100, 30) == WHITE &&	/* to */
	  Pixel(100, 40) == BLUE && Pixel(91, 40) == BLUE);

    /* rounded rectangles */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrFillRoundRect(g, 5, 5, 45, 35, 8);
    GrDrawRoundRect(g, 50, 5, 90, 35, 10);
    GrMoveTo(g, 5, 40);
    GrDrawRoundRectTo(g, 30, 75, 100);	/* the radius cut to 12 */
    CHECK(GrGetCurPos(g) == ((40UL << 16) | 5));	/* the pen stays */
    CHECK(Pixel(45, 40) == WHITE && Pixel(25, 40) == WHITE &&	/* filled */
	  Pixel(65, 40) == WHITE && Pixel(66, 40) == BLUE &&
	  Pixel(25, 25) == BLUE && Pixel(26, 26) == BLUE &&
	  Pixel(45, 25) == WHITE && Pixel(45, 24) == BLUE &&
	  Pixel(45, 55) == WHITE && Pixel(45, 56) == BLUE);
    CHECK(Pixel(90, 25) == WHITE && Pixel(70, 40) == WHITE &&	/* drawn */
	  Pixel(110, 40) == WHITE && Pixel(73, 28) == WHITE &&
	  Pixel(90, 40) == BLUE && Pixel(70, 26) == BLUE);
    CHECK(Pixel(37, 60) == WHITE && Pixel(25, 80) == WHITE &&	/* to */
	  Pixel(26, 80) == BLUE && Pixel(25, 61) == BLUE);

    /* mirrored: the arc's ends trade places, the same quarter is filled */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    GrApplyTranslation(g, 40L << 16, 30L << 16);
    GrApplyScale(g, 1L << 16, -(1L << 16));
    GrFillArc(g, -10, -10, 10, 10, 0, 90, ACT_PIE);
    GrSetNullTransform(g);
    CHECK(Pixel(65, 55) == WHITE && Pixel(65, 45) == BLUE &&
	  Pixel(55, 55) == BLUE && Pixel(55, 45) == BLUE);

    /* regions: two bands, and one with a parameter for its right edge */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    SetCol(g, WHITE);
    {
	static const word bands[] = {
	    0, 0, 9, 9, (word) -1, EOREGREC,
	    4, 0, 9, EOREGREC,
	    9, 0, 2, 7, 9, EOREGREC,
	    EOREGREC
	};
	static const word param[] = {
	    0, 0, 0x9000, 4, (word) -1, EOREGREC,
	    4, 0, 0x9000, EOREGREC,
	    EOREGREC
	};
	GrDrawRegion(g, 50, 10, (const Region *) bands, 0, 0);
	CHECK(Pixel(70, 30) == WHITE && Pixel(79, 34) == WHITE &&
	      Pixel(80, 34) == BLUE && Pixel(72, 39) == WHITE &&
	      Pixel(73, 39) == BLUE && Pixel(77, 39) == WHITE &&
	      Pixel(70, 40) == BLUE && Pixel(69, 30) == BLUE);
	GrMoveTo(g, 10, 50);
	GrDrawRegionAtCP(g, (const Region *) param, 0, 0, 19, 0);
	CHECK(Pixel(30, 70) == WHITE && Pixel(49, 74) == WHITE &&
	      Pixel(50, 70) == BLUE && Pixel(30, 75) == BLUE);
    }

    /* the window's bounds, the mask, invalidation */
    {
	Rectangle rb;
	RectDWord rd;

	CHECK(GrGetWinHandle(g) == a);
	CHECK(GrGetWinBounds(g, &rb) && rb.R_left == 0 && rb.R_top == 0 &&
	      rb.R_right == 100 && rb.R_bottom == 80);
	GrApplyTranslation(g, 10L << 16, 5L << 16);
	GrGetWinBoundsDWord(g, &rd);
	CHECK(rd.RD_left == -10 && rd.RD_top == -5 && rd.RD_right == 90 &&
	      rd.RD_bottom == 75);
	GrSetNullTransform(g);
	CHECK(GrGetMaskBounds(g, &rb) && rb.R_left == 0 && rb.R_top == 0 &&
	      rb.R_right == 100 && rb.R_bottom == 80);
	CHECK(GrTestRectInMask(g, 10, 10, 20, 20) == TRRT_IN &&
	      GrTestRectInMask(g, 70, 30, 90, 50) == TRRT_PARTIAL &&
	      GrTestRectInMask(g, 200, 200, 210, 210) == TRRT_OUT);

	/* A is plain: what is invalidated is washed white at once */
	SetCol(g, BLUE);
	GrFillRect(g, 0, 0, 100, 100);
	GrInvalRect(g, 10, 10, 19, 19);
	CHECK(Pixel(30, 30) == WHITE && Pixel(39, 39) == WHITE &&
	      Pixel(40, 40) == BLUE && Pixel(29, 30) == BLUE);
	rd.RD_left = 60; rd.RD_top = 10; rd.RD_right = 69; rd.RD_bottom = 19;
	GrInvalRectDWord(g, &rd);
	CHECK(Pixel(80, 30) == WHITE && Pixel(89, 39) == WHITE &&
	      Pixel(90, 39) == BLUE);
	GrApplyTranslation(g, 50L << 16, 40L << 16);
	GrApplyRotation(g, 45L << 16);
	GrInvalRect(g, -5, -5, 5, 5);		/* a diamond */
	GrSetNullTransform(g);
	CHECK(Pixel(70, 60) == WHITE && Pixel(76, 60) == WHITE &&
	      Pixel(70, 54) == WHITE && Pixel(75, 65) == BLUE &&
	      Pixel(65, 55) == BLUE);
    }

    /* bitmaps */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    {
	static union { Bitmap b; byte raw[32]; } mono;
	static union { Bitmap b; byte raw[32]; } rgb;
	static union { Bitmap b; byte raw[32]; } packed;
	static union { CBitmap c; byte raw[64]; } pal, pal2;
	static const byte monoData[] = { 0xf0, 0x0f, 0x80, 0x01 };
	static const byte packData[] = { 0x01, 0xf0, 0x0f, 0xff, 0xff };
	byte *p;

	CHECK(sizeof(Bitmap) == 6 && sizeof(CBitmap) == 20);
	mono.b.B_width = 16; mono.b.B_height = 2;
	mono.b.B_compact = BMC_UNCOMPACTED; mono.b.B_type = BMF_MONO;
	memcpy(mono.raw + 6, monoData, 4);
	GrDrawBitmap(g, 10, 10, &mono.b, NULL);	/* 1 black, 0 white */
	CHECK(Pixel(30, 30) == BLACK && Pixel(33, 30) == BLACK &&
	      Pixel(34, 30) == WHITE && Pixel(41, 30) == WHITE &&
	      Pixel(42, 30) == BLACK && Pixel(45, 30) == BLACK &&
	      Pixel(46, 30) == BLUE && Pixel(30, 31) == BLACK &&
	      Pixel(31, 31) == WHITE && Pixel(45, 31) == BLACK &&
	      Pixel(30, 32) == BLUE);
	SetCol(g, GREEN);
	GrFillBitmap(g, 10, 20, &mono.b, NULL);	/* 1 green, 0 left */
	CHECK(Pixel(30, 40) == GREEN && Pixel(34, 40) == BLUE &&
	      Pixel(42, 40) == GREEN && Pixel(31, 41) == BLUE);

	rgb.b.B_width = 2; rgb.b.B_height = 1;
	rgb.b.B_compact = BMC_UNCOMPACTED; rgb.b.B_type = BMF_24BIT;
	p = rgb.raw + 6;
	p[0] = 0xff; p[1] = 0; p[2] = 0; p[3] = 0; p[4] = 0xff; p[5] = 0;
	GrMoveTo(g, 50, 10);
	GrDrawBitmapAtCP(g, &rgb.b, NULL);
	CHECK(Pixel(70, 30) == RED && Pixel(71, 30) == GREEN &&
	      Pixel(72, 30) == BLUE);

	packed.b.B_width = 16; packed.b.B_height = 2;
	packed.b.B_compact = BMC_PACKBITS; packed.b.B_type = BMF_MONO;
	memcpy(packed.raw + 6, packData, sizeof(packData));
	GrDrawBitmap(g, 10, 30, &packed.b, NULL);
	CHECK(Pixel(30, 50) == BLACK && Pixel(34, 50) == WHITE &&
	      Pixel(42, 50) == BLACK && Pixel(31, 51) == BLACK &&
	      Pixel(38, 51) == BLACK && Pixel(30, 52) == BLUE);

	/* LZG: 24 bits, two lines in one stream */
	{
	    static union { Bitmap b; byte raw[6 + 64]; } lzg;
	    byte lines[2 * 8 * 3];
	    MemHandle st = LZGAllocCompressStack(0);
	    int k;
	    for (k = 0; k < 16; k++) {
		byte *q = lines + 3 * k;
		q[0] = k < 4 ? 0xff : 0; q[1] = k >= 4 && k < 8 ? 0xff : 0;
		q[2] = k >= 8 ? 0xff : 0;
	    }
	    lzg.b.B_width = 8; lzg.b.B_height = 2;
	    lzg.b.B_compact = BMC_LZG; lzg.b.B_type = BMF_24BIT;
	    CHECK(LZGCompress(lzg.raw + 6, lines, sizeof(lines), st) <= 64);
	    LZGFreeCompressStack(st);
	    GrDrawBitmap(g, 60, 70, &lzg.b, NULL);
	    CHECK(Pixel(80, 90) == RED && Pixel(83, 90) == RED &&
		  Pixel(84, 90) == GREEN && Pixel(87, 90) == GREEN &&
		  Pixel(80, 91) == BLUE && Pixel(87, 91) == BLUE);
	}

	/* GrDrawImage: pixels 4 by 4, a border in the line color */
	{
	    static union { Bitmap b; byte raw[6 + 6]; } im;
	    im.b.B_width = 2; im.b.B_height = 2;
	    im.b.B_compact = BMC_UNCOMPACTED; im.b.B_type = BMF_MONO;
	    im.raw[6] = 0x80; im.raw[7] = 0x40;
	    GrDrawImage(g, 5, 60, IBS_4, &im.b);
	    CHECK(Pixel(25, 80) == BLACK && Pixel(28, 83) == BLACK &&
		  Pixel(29, 80) == WHITE && Pixel(32, 83) == WHITE &&
		  Pixel(25, 84) == WHITE && Pixel(29, 87) == BLACK &&
		  Pixel(33, 80) != BLACK);
	    im.b.B_height = 1; im.b.B_type = BMF_24BIT;
	    im.raw[6] = 0xff; im.raw[7] = 0; im.raw[8] = 0;
	    im.raw[9] = 0; im.raw[10] = 0; im.raw[11] = 0xff;
	    GrSetLineColor(g, CF_INDEX, C_BLACK, 0, 0);
	    GrDrawImage(g, 40, 64, IBS_4 | IF_BORDER, &im.b);
	    CHECK(Pixel(60, 84) == RED && Pixel(62, 86) == RED &&
		  Pixel(63, 85) == BLACK && Pixel(62, 87) == BLACK &&
		  Pixel(64, 84) == BLUE && Pixel(66, 86) == BLUE &&
		  Pixel(67, 84) == BLACK && Pixel(66, 87) == BLACK);
	}

	/* complex, 4 bits with a palette, in two slices */
	pal.c.CB_simple.B_width = 2; pal.c.CB_simple.B_height = 2;
	pal.c.CB_simple.B_compact = BMC_UNCOMPACTED;
	pal.c.CB_simple.B_type = BMF_4BIT | BMT_COMPLEX | BMT_PALETTE;
	pal.c.CB_startScan = 0; pal.c.CB_numScans = 1;
	pal.c.CB_palette = 20; pal.c.CB_data = 28;
	pal.c.CB_xres = pal.c.CB_yres = 72;
	p = pal.raw + 20;
	p[0] = 2; p[1] = 0;			/* two colors: red, green */
	p[2] = 0xff; p[3] = 0; p[4] = 0; p[5] = 0; p[6] = 0xff; p[7] = 0;
	pal.raw[28] = 0x01;			/* red, green */
	pal2 = pal;
	pal2.c.CB_startScan = 1;
	pal2.raw[28] = 0x10;			/* green, red */
	nextSlice = &pal2.c.CB_simple;
	GrDrawBitmap(g, 60, 30, &pal.c.CB_simple, NextSlice);
	CHECK(Pixel(80, 50) == RED && Pixel(81, 50) == GREEN &&
	      Pixel(80, 51) == GREEN && Pixel(81, 51) == RED &&
	      Pixel(80, 52) == BLUE);
	/* into a graphics string: the first slice in the element, the
	 * second a GSE_BITMAP_SLICE after it; played, both drawn */
	{
	    MemHandle sb = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	    word sc = 0, n = 0, last = 0;
	    GStateHandle sg = GrCreateGString(sb, GST_CHUNK, &sc), sl;
	    byte buf[80];
	    nextSlice = &pal2.c.CB_simple;
	    GrDrawBitmap(sg, 0, 0, &pal.c.CB_simple, NextSlice);
	    CHECK(nextSlice == NULL);
	    CHECK(GrEndGString(sg) == GSET_NO_ERROR);
	    GrDestroyGString(sg, 0, GSKT_LEAVE_DATA);
	    sl = GrLoadGString(sb, GST_CHUNK, sc);
	    CHECK(GrGetGStringElement(g, sl, sizeof(buf), buf, &n) ==
		  GR_DRAW_BITMAP);
	    GrSetGStringPos(sl, GSSPT_SKIP_1, 0);
	    CHECK(GrGetGStringElement(g, sl, sizeof(buf), buf, &n) ==
		  GSE_BITMAP_SLICE &&
		  n == 3 + sizeof(CBitmap) + 1 &&
		  ((CBitmap *) (buf + 3))->CB_startScan == 1 &&
		  ((CBitmap *) (buf + 3))->CB_data == sizeof(CBitmap) &&
		  buf[3 + sizeof(CBitmap)] == 0x10);
	    GrSetGStringPos(sl, GSSPT_BEGINNING, 0);
	    SetCol(g, BLUE);
	    GrFillRect(g, 60, 30, 61, 31);
	    CHECK(GrDrawGString(g, sl, 60, 30, 0, &last) == GSRT_COMPLETE &&
		  last == GR_END_GSTRING);
	    CHECK(Pixel(80, 50) == RED && Pixel(81, 50) == GREEN &&
		  Pixel(80, 51) == GREEN && Pixel(81, 51) == RED);
	    /* copied with its slice */
	    {
		word dc = 0;
		GStateHandle dg = GrCreateGString(sb, GST_CHUNK, &dc);
		GrSetGStringPos(sl, GSSPT_BEGINNING, 0);
		CHECK(GrCopyGString(sl, dg, 0) == GSRT_COMPLETE);
		CHECK(GrEndGString(dg) == GSET_NO_ERROR);
		GrDestroyGString(dg, 0, GSKT_LEAVE_DATA);
		MemLock(sb);
		CHECK(LMemGetChunkSizeHandles(sb, dc) ==
		      LMemGetChunkSizeHandles(sb, sc) &&
		      !memcmp(LMemDerefHandles(sb, dc),
			      LMemDerefHandles(sb, sc),
			      LMemGetChunkSizeHandles(sb, sc)));
		MemUnlock(sb);
	    }
	    GrDestroyGString(sl, 0, GSKT_LEAVE_DATA);
	    MemFree(sb);
	}

	/* scaled: twice, half, mirrored in x and in y */
	GrApplyScale(g, 2L << 16, 2L << 16);
	GrDrawBitmap(g, 5, 35, &mono.b, NULL);
	GrSetNullTransform(g);
	CHECK(Pixel(30, 90) == BLACK && Pixel(37, 91) == BLACK &&
	      Pixel(38, 90) == WHITE && Pixel(53, 91) == WHITE &&
	      Pixel(54, 90) == BLACK && Pixel(61, 91) == BLACK &&
	      Pixel(62, 90) == BLUE && Pixel(31, 93) == BLACK &&
	      Pixel(32, 92) == WHITE && Pixel(60, 93) == BLACK &&
	      Pixel(30, 94) == BLUE);
	GrApplyScale(g, 1L << 15, 1L << 15);
	GrDrawBitmap(g, 20, 100, &mono.b, NULL);
	GrSetNullTransform(g);
	CHECK(Pixel(30, 70) == BLACK && Pixel(31, 70) == BLACK &&
	      Pixel(32, 70) == WHITE && Pixel(35, 70) == WHITE &&
	      Pixel(36, 70) == BLACK && Pixel(37, 70) == BLACK &&
	      Pixel(38, 70) == BLUE && Pixel(30, 71) == BLUE);
	GrApplyScale(g, -(1L << 16), 1L << 16);
	GrDrawBitmap(g, -20, 60, &rgb.b, NULL);
	GrSetNullTransform(g);
	CHECK(Pixel(37, 80) == BLUE && Pixel(38, 80) == GREEN &&
	      Pixel(39, 80) == RED && Pixel(40, 80) == BLUE);
	GrApplyScale(g, 1L << 16, -(1L << 16));
	GrDrawBitmap(g, 50, -76, &mono.b, NULL);
	GrSetNullTransform(g);
	CHECK(Pixel(70, 96) == BLACK && Pixel(74, 96) == WHITE &&
	      Pixel(71, 95) == WHITE && Pixel(85, 95) == BLACK &&
	      Pixel(70, 94) == BLUE && Pixel(70, 97) == BLUE);

	/* rotated by 90 degrees: x' = 50 + y, y' = 70 - x; the top edge
	 * goes up from 70, 90 (17 pixels: 16 scaled to the 17 of the
	 * line), the two scan lines step right */
	GrApplyTranslation(g, 50L << 16, 70L << 16);
	GrApplyRotation(g, 90L << 16);
	GrDrawBitmap(g, 0, 0, &mono.b, NULL);
	GrSetNullTransform(g);
	CHECK(Pixel(70, 90) == BLACK && Pixel(70, 86) == BLACK &&
	      Pixel(70, 85) == WHITE && Pixel(70, 78) == WHITE &&
	      Pixel(70, 77) == BLACK && Pixel(70, 74) == BLACK &&
	      Pixel(70, 73) == BLUE && Pixel(70, 91) == BLUE &&
	      Pixel(71, 89) == BLACK && Pixel(71, 88) == WHITE &&
	      Pixel(71, 75) == WHITE && Pixel(71, 74) == BLACK &&
	      Pixel(72, 85) == BLUE);

	{				/* rotated by 45 degrees */
	    static union { Bitmap b; byte raw[32]; } sq;
	    sq.b.B_width = 8; sq.b.B_height = 8;
	    sq.b.B_compact = BMC_UNCOMPACTED; sq.b.B_type = BMF_MONO;
	    memset(sq.raw + 6, 0xff, 8);
	    SetCol(g, BLUE);
	    GrFillRect(g, 0, 0, 30, 30);
	    GrApplyTranslation(g, 15L << 16, 5L << 16);
	    GrApplyRotation(g, -(45L << 16));	/* clockwise */
	    GrDrawBitmap(g, 0, 0, &sq.b, NULL);
	    GrSetNullTransform(g);
	    {				/* a diamond without holes */
		int xx, yy, holes = 0;
		for (yy = 26; yy <= 35; yy++) {
		    int l = 99, r = -1;
		    for (xx = 20; xx < 50; xx++)
			if (Pixel(xx, yy) == BLACK) {
			    if (l == 99)
				l = xx;
			    r = xx;
			}
		    for (xx = l; xx <= r; xx++)
			holes += Pixel(xx, yy) != BLACK;
		}
		CHECK(holes == 0);
	    }
	    CHECK(Pixel(34, 25) == BLACK && Pixel(35, 25) == BLACK &&
		  Pixel(33, 25) == BLUE && Pixel(34, 24) == BLUE &&
		  Pixel(29, 30) == BLACK && Pixel(40, 30) == BLACK &&
		  Pixel(28, 30) == BLUE && Pixel(41, 30) == BLUE &&
		  Pixel(35, 36) == BLACK && Pixel(36, 36) == BLACK &&
		  Pixel(35, 37) == BLUE);
	}

	/* a complex one at 144 dpi: half the size */
	pal.c.CB_xres = pal.c.CB_yres = 144;
	pal.c.CB_simple.B_width = 4;
	pal.raw[28] = 0x00; pal.raw[29] = 0x11;	/* red red green green */
	pal.c.CB_numScans = 2; pal.c.CB_simple.B_height = 2;
	GrDrawBitmap(g, 60, 40, &pal.c.CB_simple, NULL);
	CHECK(Pixel(80, 60) == RED && Pixel(81, 60) == GREEN &&
	      Pixel(82, 60) == BLUE && Pixel(80, 61) == BLUE);
    }

    /* GrBitBlt: copy, move (the source invalid, washed white), clear,
     * and from under B (that part of the destination invalid) */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 60, 79, 79);
    SetCol(g, RED);
    GrFillRect(g, 2, 62, 11, 71);		/* 22..30, 82..90 */
    GrFillRect(g, 74, 62, 90, 71);		/* 94..99 */
    GrBitBlt(g, 2, 62, 22, 62, 10, 10, BLTM_COPY);
    CHECK(Pixel(45, 85) == RED && Pixel(25, 85) == RED &&
	  Pixel(53, 85) == BLUE && Pixel(45, 92) == BLUE);
    GrBitBlt(g, 22, 62, 42, 62, 10, 10, BLTM_MOVE);
    CHECK(Pixel(65, 85) == RED && Pixel(45, 85) == WHITE &&
	  Pixel(51, 85) == WHITE && Pixel(52, 85) == BLUE);
    GrBitBlt(g, 42, 62, 52, 62, 10, 10, BLTM_CLEAR);
    CHECK(Pixel(73, 85) == RED && Pixel(80, 85) == RED &&
	  Pixel(65, 85) == WHITE && Pixel(71, 85) == WHITE);
    GrBitBlt(g, 75, 62, 0, 62, 10, 10, BLTM_COPY);
    CHECK(Pixel(21, 85) == RED && Pixel(24, 85) == RED &&
	  Pixel(26, 85) == WHITE && Pixel(29, 85) == WHITE &&
	  Pixel(97, 85) == RED);
    /* WinScroll: the document 5 right, 3 down; what comes into view
     * washed white; then back */
    {
	PointWWFixed amt;
	SetCol(g, BLUE);
	GrFillRect(g, 0, 0, 40, 30);
	SetCol(g, RED);
	GrFillRect(g, 0, 0, 10, 10);		/* 20..29, 20..29 */
	WinScroll(a, 5L << 16, 3L << 16, &amt);
	CHECK(amt.PF_x.WWF_int == 5 && amt.PF_x.WWF_frac == 0 &&
	      amt.PF_y.WWF_int == 3);
	CHECK(Pixel(22, 30) == WHITE && Pixel(30, 21) == WHITE &&
	      Pixel(25, 23) == RED && Pixel(34, 32) == RED &&
	      Pixel(35, 32) == BLUE && Pixel(34, 33) == BLUE &&
	      Pixel(60, 40) == BLUE);
	SetCol(g, GREEN);
	GrFillRect(g, 0, 0, 1, 1);		/* the document moved too */
	CHECK(Pixel(25, 23) == GREEN && Pixel(24, 23) == WHITE);
	WinScroll(a, -(5L << 16), -(3L << 16), &amt);
	CHECK(amt.PF_x.WWF_int == -5 && Pixel(20, 20) == GREEN &&
	      Pixel(29, 29) == RED);
	WinScroll(a, 1L << 15, 0, &amt);	/* half a pixel: no move */
	CHECK(amt.PF_x.WWF_int == 0 && amt.PF_x.WWF_frac == 0x8000 &&
	      Pixel(20, 20) == GREEN);
    }

    /* huge bitmaps: each block of the huge array a slice */
    {
	VMFileHandle vm;
	VMBlockHandle hb, hp;
	CBitmap *c;
	void *dir, *el;
	word sz;
	static const byte pk[3][3] = {
	    { 0x01, 0xff, 0x00 }, { 0xff, 0x0f }, { 0x01, 0x00, 0xf0 }
	};
	word k;

	FileSetStandardPath(SP_TOP);
	vm = VMOpen("HB.VM", 0, VMO_CREATE_TRUNCATE, 0);
	CHECK(vm != 0);
	hb = HugeBitmap(vm, 60, 40);
	CHECK(HAL_COUNT(HugeArrayLock(vm, hb, 0, &el, &sz)) < 40);
	HugeArrayUnlock(el);			/* more than one block */
	GrDrawHugeBitmap(g, 2, 2, vm, hb);
	CHECK(Pixel(27, 22) == HugeRow(0) && Pixel(27, 44) == HugeRow(22) &&
	      Pixel(27, 45) == HugeRow(23) && Pixel(81, 61) == HugeRow(39) &&
	      Pixel(82, 61) != HugeRow(39) && Pixel(27, 62) != HugeRow(39));
	/* scaled: through the source scan lines */
	GrApplyScale(g, 2L << 16, 2L << 16);
	GrDrawHugeBitmap(g, 2, 2, vm, hb);
	GrSetNullTransform(g);
	CHECK(Pixel(34, 24) == HugeRow(0) && Pixel(34, 25) == HugeRow(0) &&
	      Pixel(34, 70) == HugeRow(23) && Pixel(34, 84) == HugeRow(30));
	/* PackBits: one packed scan line per element */
	hp = HugeArrayCreate(vm, 0, sizeof(HugeArrayDirectory) +
			     sizeof(CBitmap));
	HugeArrayLockDir(vm, hp, &dir);
	c = (CBitmap *) ((byte *) dir + sizeof(HugeArrayDirectory));
	memset(c, 0, sizeof(*c));
	c->CB_simple.B_width = 16;
	c->CB_simple.B_height = 3;
	c->CB_simple.B_compact = BMC_PACKBITS;
	c->CB_simple.B_type = BMF_MONO | BMT_COMPLEX;
	c->CB_numScans = 3;
	c->CB_xres = c->CB_yres = 72;
	HugeArrayDirty(dir);
	HugeArrayUnlockDir(dir);
	for (k = 0; k < 3; k++)
	    HugeArrayAppend(vm, hp, (word) (k == 1 ? 2 : 3), pk[k]);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 30, 10);
	SetCol(g, BLACK);
	GrMoveTo(g, 4, 4);
	GrDrawHugeBitmapAtCP(g, vm, hp);
	CHECK(Pixel(24, 24) == BLACK && Pixel(31, 24) == BLACK &&
	      Pixel(32, 24) == WHITE && Pixel(24, 25) == WHITE &&
	      Pixel(28, 25) == BLACK && Pixel(39, 25) == BLACK &&
	      Pixel(32, 26) == BLACK && Pixel(36, 26) == WHITE &&
	      Pixel(24, 27) == WHITE);
	CHECK(VMClose(vm, FALSE) == 0);
    }

    /* bitmaps to draw into: the memory video driver */
    {
	GeodeHandle mdrv;
	VMFileHandle vm;
	VMBlockHandle b24, b4, bm;
	GStateHandle g24, g4, gm;
	XYValueAsDWord sz;

	FileSetStandardPath(SP_VIDEO_DRIVERS);
	mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			      VIDEO_PROTO_MINOR, &e);
	CHECK(mdrv != 0);
	GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
	FileSetStandardPath(SP_TOP);
	vm = VMOpen("BM.VM", 0, VMO_CREATE_TRUNCATE, 0);
	CHECK(vm != 0);

	/* 24 bits: white at first, drawn into, then drawn on the screen */
	b24 = GrCreateBitmap(BMF_24BIT, 40, 30, vm, 0, &g24);
	CHECK(b24 != 0 && GrGetPoint(g24, 0, 0) == 0xffffffUL &&
	      GrGetPoint(g24, 39, 29) == 0xffffffUL);
	SetCol(g24, RED);
	GrFillRect(g24, 5, 5, 15, 10);
	SetCol(g24, BLUE);
	GrDrawLine(g24, 0, 20, 39, 20);
	CHECK(GrGetPoint(g24, 5, 5) == 0x0000ffUL &&	/* red: al */
	      GrGetPoint(g24, 14, 9) == 0x0000ffUL &&
	      GrGetPoint(g24, 15, 9) == 0xffffffUL &&
	      GrGetPoint(g24, 30, 20) == 0xff0000UL &&	/* blue: high */
	      GrGetPoint(g24, 30, 21) == 0xffffffUL);
	GrDrawHugeBitmap(g, 2, 2, vm, b24);
	CHECK(Pixel(22, 22) == WHITE && Pixel(27, 27) == RED &&
	      Pixel(36, 31) == RED && Pixel(37, 31) == WHITE &&
	      Pixel(50, 42) == BLUE && Pixel(61, 51) == WHITE);
	/* GrSetVMFile: the bitmap window's VM file changed (after
	 * VMSaveAs) and back */
	{
	    GState *gs24 = MemLock(g24);
	    WindowHandle w24 = gs24->GS_window;
	    Window *w;
	    MemUnlock(g24);
	    GrSetVMFile(g24, (VMFileHandle) 0x1234);
	    w = MemLock(w24);
	    CHECK(OptrToHandle(w->W_bitmap) == 0x1234 &&
		  OptrToChunk(w->W_bitmap) == b24);
	    MemUnlock(w24);
	    GrSetVMFile(g24, vm);
	    w = MemLock(w24);
	    CHECK(OptrToHandle(w->W_bitmap) == vm);
	    MemUnlock(w24);
	}
	/* the resolution: the size in points and the scale */
	GrSetBitmapRes(g24, 144, 144);
	CHECK(GrGetBitmapRes(g24) == ((144UL << 16) | 144));
	sz = GrGetHugeBitmapSize(vm, b24);
	CHECK(sz == ((15UL << 16) | 20));
	GrDestroyBitmap(g24, BMD_LEAVE_DATA);	/* for vmcheck.py */
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 50, 40);
	GrDrawHugeBitmap(g, 2, 2, vm, b24);	/* still there: at 144 dpi */
	CHECK(Pixel(25, 25) == RED && Pixel(29, 26) == RED &&
	      Pixel(30, 25) == WHITE && Pixel(24, 25) == WHITE &&
	      Pixel(37, 32) == BLUE && Pixel(37, 33) == WHITE);
	/* compacted (PackBits) and back: drawn the same */
	{
	    VMBlockHandle cb = GrCompactBitmap(vm, b24, vm), ub;
	    void *el;
	    word esz;
	    CHECK(HugeArrayGetCount(vm, cb) == 30);
	    HugeArrayLock(vm, cb, 0, &el, &esz);
	    CHECK(esz < 10);			/* a white line: 2 runs */
	    HugeArrayUnlock(el);
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 50, 40);
	    GrDrawHugeBitmap(g, 2, 2, vm, cb);
	    CHECK(Pixel(25, 25) == RED && Pixel(29, 26) == RED &&
		  Pixel(30, 25) == WHITE && Pixel(37, 32) == BLUE &&
		  Pixel(37, 33) == WHITE);
	    ub = GrUncompactBitmap(vm, cb, vm);
	    CHECK(HugeArrayGetCount(vm, ub) == 30);
	    HugeArrayLock(vm, ub, 20, &el, &esz);
	    CHECK(esz == 120 && ((byte *) el)[2] == 0xff &&
		  ((byte *) el)[0] == 0 && ((byte *) el)[119] == 0xff);
	    HugeArrayUnlock(el);
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 50, 40);
	    GrDrawHugeBitmap(g, 2, 2, vm, ub);
	    CHECK(Pixel(25, 25) == RED && Pixel(37, 32) == BLUE &&
		  Pixel(30, 25) == WHITE);
	    HugeArrayDestroy(vm, cb);
	    HugeArrayDestroy(vm, ub);
	}
	/* GrGetBitmap: from the screen, 24 bits */
	{
	    MemHandle gb;
	    XYSize got;
	    const Bitmap *gbm;
	    const byte *px;
	    gb = GrGetBitmap(g, 4, 5, 3, 2, &got);
	    CHECK(gb != 0 && got.XYS_width == 3 && got.XYS_height == 2);
	    if (gb) {
		gbm = MemLock(gb);
		px = (const byte *) (gbm + 1);
		CHECK(gbm->B_width == 3 && gbm->B_height == 2 &&
		      gbm->B_type == BMF_24BIT &&
		      px[0] == 0xff && px[1] == 0xff && px[2] == 0xff &&
		      px[3] == 0xff && px[4] == 0 && px[5] == 0);
		MemFree(gb);
	    }
	    gb = GrGetBitmap(g, 95, 70, 20, 20, &got);	/* cut at A's end */
	    CHECK(got.XYS_width == 5 && got.XYS_height == 10);
	    if (gb)
		MemFree(gb);
	}

	/* 4 bits: palette indices (GrGetPoint: the index in the high byte,
	 * as RGBColorAsDWord in GRGETPOINT) */
	b4 = GrCreateBitmap(BMF_4BIT, 20, 10, vm, 0, &g4);
	SetCol(g4, 0x0000aaUL);			/* C_BLUE */
	GrFillRect(g4, 0, 0, 7, 10);
	CHECK(GrGetPoint(g4, 0, 0) == 0x01aa0000UL &&
	      GrGetPoint(g4, 6, 9) == 0x01aa0000UL &&
	      GrGetPoint(g4, 7, 0) == 0x0fffffffUL);
	GrDrawHugeBitmap(g, 2, 40, vm, b4);
	CHECK(Pixel(22, 60) == 0x0000aaUL && Pixel(28, 69) == 0x0000aaUL &&
	      Pixel(29, 60) == WHITE);
	/* bitmaps of more colors converted: 24 and 8 bits to 4 */
	{
	    static union { Bitmap b; byte raw[6 + 4 * 3]; } c24;
	    static union { Bitmap b; byte raw[6 + 4]; } c8;
	    byte *q = c24.raw + 6;
	    c24.b.B_width = 4; c24.b.B_height = 1;
	    c24.b.B_compact = BMC_UNCOMPACTED; c24.b.B_type = BMF_24BIT;
	    q[0] = 0; q[1] = 0; q[2] = 0xaa;		/* C_BLUE */
	    q[3] = 0xff; q[4] = 0xff; q[5] = 0xff;
	    q[6] = 0; q[7] = 0xaa; q[8] = 0;		/* C_GREEN */
	    q[9] = 0xf0; q[10] = 0x50; q[11] = 0x50;	/* near C_LIGHT_RED */
	    GrDrawBitmap(g4, 10, 2, &c24.b, NULL);
	    CHECK(GrGetPoint(g4, 10, 2) == 0x01aa0000UL &&
		  GrGetPoint(g4, 11, 2) == 0x0fffffffUL &&
		  GrGetPoint(g4, 12, 2) == 0x0200aa00UL &&
		  GrGetPoint(g4, 13, 2) == 0x0c5555ffUL);
	    c8.b.B_width = 4; c8.b.B_height = 1;
	    c8.b.B_compact = BMC_UNCOMPACTED; c8.b.B_type = BMF_8BIT;
	    c8.raw[6] = 4; c8.raw[7] = 15; c8.raw[8] = 2; c8.raw[9] = 0;
	    GrDrawBitmap(g4, 10, 4, &c8.b, NULL);
	    CHECK(GrGetPoint(g4, 10, 4) == 0x040000aaUL &&
		  GrGetPoint(g4, 11, 4) == 0x0fffffffUL &&
		  GrGetPoint(g4, 12, 4) == 0x0200aa00UL &&
		  GrGetPoint(g4, 13, 4) == 0);
	}
	GrDestroyBitmap(g4, BMD_KILL_DATA);

	/* 8 bits with a palette: the window's palette realized goes into
	 * the bitmap's header (DR_VID_SET_PALETTE), and drawn indices take
	 * it; DR_VID_GET_PALETTE reads it */
	{
	    GStateHandle g8;
	    VMBlockHandle b8 = GrCreateBitmap(BMF_8BIT | BMT_PALETTE, 4, 2, vm,
					      0, &g8);
	    WindowHandle w8 = GrGetWinHandle(g8);
	    void *dir;
	    const CBitmap *c;
	    const byte *pe;
	    byte got[6];
	    DriverRegs dr;
	    void *strat = NULL;

	    GrSetAreaColor(g8, CF_INDEX, 5, 0, 0);
	    GrFillRect(g8, 0, 0, 4, 2);
	    CHECK(GrGetPoint(g8, 0, 0) == 0x05aa00aaUL);	/* C_VIOLET */
	    CHECK(GrCreatePalette(g8) != 0);
	    GrSetPaletteEntry(g8, 5, 0x10, 0x20, 0x30);
	    WinRealizePalette(w8);
	    CHECK(GrGetPoint(g8, 1, 1) == 0x05302010UL);
	    HugeArrayLockDir(vm, b8, &dir);
	    c = &((EditableBitmap *) dir)->EB_bm;
	    pe = (const byte *) c + c->CB_palette;
	    CHECK(c->CB_palette && pe[0] == 0 && pe[1] == 1 &&
		  pe[2 + 15] == 0x10 && pe[2 + 16] == 0x20 &&
		  pe[2 + 17] == 0x30 && pe[2 + 12] == 0xaa);
	    HugeArrayUnlockDir(dir);
	    WinGetInfo(w8, WIT_STRATEGY, &strat);
	    memset(&dr, 0, sizeof(dr));
	    memset(got, 0, sizeof(got));
	    dr.DR_ax = 4;
	    dr.DR_cx = 2;
	    dr.DR_dsSi = got;
	    dr.DR_esDi = MemLock(w8);
	    (void) ((DriverStrategy *) strat)(DR_VID_GET_PALETTE, &dr);
	    MemUnlock(w8);
	    CHECK(dr.DR_cx == 2 && got[0] == 0xaa && got[1] == 0 &&
		  got[2] == 0 && got[3] == 0x10 && got[5] == 0x30);
	    GrDestroyBitmap(g8, BMD_KILL_DATA);
	}

	/* monochrome with a mask: drawing goes to the data, editing the
	 * mask to the mask; only what the mask has is drawn */
	bm = GrCreateBitmap(BMF_MONO | BMT_MASK, 16, 16, vm, 0, &gm);
	SetCol(gm, BLACK);
	GrFillRect(gm, 2, 2, 6, 6);
	/* (monochrome: the bit in the high byte, 1 black) */
	CHECK(GrGetPoint(gm, 2, 2) == MONO_BLACK &&
	      GrGetPoint(gm, 6, 6) == 0xffffffUL);
	GrSetBitmapMode(gm, BM_EDIT_MASK, 0);
	CHECK(GrGetBitmapMode(gm) == BM_EDIT_MASK);
	CHECK(GrGetPoint(gm, 0, 0) == 0xffffffUL);	/* the mask: clear */
	GrFillRect(gm, 0, 0, 4, 4);
	CHECK(GrGetPoint(gm, 3, 3) == MONO_BLACK &&
	      GrGetPoint(gm, 4, 4) == 0xffffffUL);
	GrSetBitmapMode(gm, 0, 0);
	CHECK(GrGetPoint(gm, 4, 4) == MONO_BLACK);	/* the data again */
	SetCol(g, BLUE);
	GrFillRect(g, 40, 2, 60, 22);
	SetCol(g, BLACK);
	GrDrawHugeBitmap(g, 40, 2, vm, bm);
	CHECK(Pixel(62, 24) == BLACK && Pixel(63, 25) == BLACK &&
	      Pixel(64, 24) == BLUE && Pixel(62, 26) == BLUE &&
	      Pixel(61, 23) == WHITE);		/* masked, a 0 bit */
	/* 24 bits to monochrome: black, white, a grey dithered */
	{
	    static union { Bitmap b; byte raw[6 + 8 * 8 * 3]; } cm;
	    word xx, yy, black = 0;
	    cm.b.B_width = 8; cm.b.B_height = 8;
	    cm.b.B_compact = BMC_UNCOMPACTED; cm.b.B_type = BMF_24BIT;
	    for (yy = 0; yy < 8; yy++)
		for (xx = 0; xx < 8; xx++)
		    memset(cm.raw + 6 + 3 * (yy * 8 + xx),
			   xx < 2 ? 0 : xx < 4 ? 0xff : 0x80, 3);
	    GrSetBitmapMode(gm, 0, 0);
	    GrDrawBitmap(gm, 8, 8, &cm.b, NULL);
	    CHECK(GrGetPoint(gm, 8, 8) == MONO_BLACK &&
		  GrGetPoint(gm, 9, 15) == MONO_BLACK &&
		  GrGetPoint(gm, 10, 8) == 0xffffffUL &&
		  GrGetPoint(gm, 11, 15) == 0xffffffUL);
	    for (yy = 8; yy < 16; yy++)
		for (xx = 12; xx < 16; xx++)
		    black += GrGetPoint(gm, (sword) xx, (sword) yy) ==
			     MONO_BLACK;
	    CHECK(black >= 10 && black <= 22);
	}
	GrDestroyBitmap(gm, BMD_KILL_DATA);
	CHECK(VMClose(vm, FALSE) == 0);
    }

    /* text: Berkeley, the default font, 10 point: "H" is a 6x8 picture
     * 2 below the top, 7 wide; "i" 3, a space 4; the underline 11 below
     * the top, 1 high; the baseline 10 */
    {
	FontEnumStruct fes[4];
	char name[FID_NAME_LEN];
	dword size;
	word style;
	XYValueAsDWord cp;

	CHECK(GrEnumFonts(NULL, 0, FEF_BITMAPS, 0) == 1);
	CHECK(GrEnumFonts(fes, 4, FEF_BITMAPS | FEF_DOWNCASE, 0) == 1 &&
	      fes[0].FES_ID == FID_BERKELEY &&
	      !strcmp(fes[0].FES_name, "berkeley"));
	CHECK(GrCheckFontAvailName(FEF_BITMAPS | FEF_DOWNCASE, 0,
				   "BERKELEY") == FID_BERKELEY);
	CHECK(GrCheckFontAvailName(FEF_BITMAPS, 0, "BERKELEY") ==
	      FID_INVALID);
	CHECK(GrCheckFontAvailID(FEF_OUTLINES, 0, FID_BERKELEY) ==
	      FID_INVALID);
	CHECK(GrGetFontName(FID_BERKELEY, name) == 8 &&
	      !strcmp(name, "Berkeley"));
	CHECK(GrFindNearestPointsize(FID_BERKELEY, 0xb8000UL, 0, &style,
				     &size) && size == 12UL << 16);
	CHECK(GrGetDefFontID(&size) == FID_BERKELEY && size == 10UL << 16);

	CHECK(GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) == 12 &&
	      GrFontMetrics(g, GFMI_ASCENT_ROUNDED) == 9 &&
	      GrFontMetrics(g, GFMI_STRIKE_POS) == 0x66600UL &&
	      GrFontMetrics(g, GFMI_FIRST_CHAR) == (32UL << 16));
	CHECK(GrCharWidth(g, 'H') == 7UL << 16);
	CHECK(GrTextWidth(g, "Hi", 0) == 10 && GrTextWidth(g, "H i", 2) == 11);
	GrSetTextSpacePad(g, 2UL << 16);
	CHECK(GrTextWidth(g, "H i", 0) == 16);
	GrSetTextSpacePad(g, 0);
	GrSetFont(g, 0, 12UL << 16);
	CHECK(GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) == 15);
	GrSetFont(g, 0, 11UL << 16);		/* none: the nearest */
	CHECK(GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) == 12 ||
	      GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) == 15);
	GrSetFont(g, FID_BERKELEY, 10UL << 16);

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 99, 40);
	GrDrawText(g, 5, 5, "Hi", 0);
	CHECK(Pixel(25, 27) == BLACK && Pixel(30, 27) == BLACK &&
	      Pixel(27, 27) == WHITE && Pixel(27, 30) == BLACK &&
	      Pixel(25, 26) == WHITE && Pixel(25, 35) == WHITE &&
	      Pixel(32, 27) == BLACK && Pixel(32, 28) == WHITE &&
	      Pixel(33, 29) == BLACK && Pixel(34, 29) == WHITE);
	cp = GrGetCurPos(g);
	CHECK(DWORD_X(cp) == 15 && DWORD_Y(cp) == 5);
	GrDrawTextAtCP(g, "H", 0);		/* on from there */
	CHECK(Pixel(35, 27) == BLACK && Pixel(34, 27) == WHITE);

	GrSetTextStyle(g, TS_UNDERLINE, 0);
	GrDrawText(g, 40, 5, "H", 0);
	CHECK(Pixel(60, 36) == BLACK && Pixel(66, 36) == BLACK &&
	      Pixel(67, 36) == WHITE && Pixel(60, 37) == WHITE &&
	      Pixel(62, 35) == WHITE);
	GrSetTextStyle(g, 0, TS_UNDERLINE);

	GrSetTextMode(g, TM_DRAW_BASE, 0);
	GrDrawChar(g, 70, 20, 'H');
	CHECK(Pixel(90, 32) == BLACK && Pixel(90, 31) == WHITE &&
	      Pixel(90, 39) == BLACK && Pixel(90, 40) == WHITE);
	GrSetTextMode(g, 0, TM_DRAW_BASE);

	/* a text field: the runs with their attributes, the position on
	 * after each; the underline ends at the limit; the auto hyphen */
	{
	    GDF_vars v;
	    XYValueAsDWord cp;
	    word hy = (word) GrTextWidth(g, "-", 0);

	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 99, 40);
	    FieldVars(&v, 5, 0xffff, 0);
	    fieldCalls = fieldFirsts = 0;
	    GrDrawTextField(g, &v);
	    CHECK(fieldCalls == 2 && fieldFirsts == 1);
	    CHECK(Pixel(25, 27) == BLACK && Pixel(32, 27) == BLACK &&
		  Pixel(35, 27) == RED && Pixel(34, 27) == WHITE);
	    CHECK(Pixel(35, 36) == RED && Pixel(41, 36) == RED &&
		  Pixel(42, 36) == WHITE && Pixel(30, 36) == WHITE);
	    CHECK(v.GDFV_saved.GDFS_drawPos.PWBF_x.WBF_int == 22 &&
		  v.GDFV_saved.GDFS_drawPos.PWBF_x.WBF_frac == 0);
	    cp = GrGetCurPos(g);
	    CHECK(DWORD_X(cp) == 22 && DWORD_Y(cp) == 5);

	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 99, 40);
	    FieldVars(&v, 5, 18, HF_AUTO_HYPHEN);
	    GrDrawTextField(g, &v);
	    CHECK(Pixel(35, 36) == RED && Pixel(37, 36) == RED &&
		  Pixel(38, 36) == WHITE && Pixel(43, 36) == WHITE);
	    cp = GrGetCurPos(g);
	    CHECK(hy && DWORD_X(cp) == 22 + hy);
	    CHECK(v.GDFV_saved.GDFS_drawPos.PWBF_x.WBF_int == 22);
	    GrSetTextStyle(g, 0, TS_UNDERLINE);
	    GrSetTextColor(g, CF_RGB, 0, 0, 0);
	}

	/* the text object's measuring: H is 7 wide, i 3, a space 4.  A
	 * field that fits ends the paragraph at the null; one that does
	 * not breaks before the word that overflows (the space before
	 * it stays on the line, unpadded), or at the character without
	 * word wrap; a tab ends the field, a carriage return the line */
	{
	    TOC_vars v;
	    GTP_vars p;
	    word pos;

	    calcHeights = 0;
	    CalcField(g, &v, "Hi Hi Hi", 100, 0);
	    CHECK(v.TOCV_ext.TOCE_nChars == 8 &&
		  v.TOCV_ext.TOCE_fieldWidth.WBF_int == 38 &&
		  v.TOCV_ext.TOCE_justWidth == 38);
	    CHECK(v.TOCV_ext.TOCE_lineFlags ==
		  (0x4000 | 0x0400));	/* LF_ENDS_PARAGRAPH, ..._IN_NULL */
	    CHECK(v.TOCV_ext.TOCE_flags & TOCF_LINE_TERMINATED);
	    CHECK(v.TOCV_ext.TOCE_nSpaces == 2);
	    CHECK(v.TOCV_ext.TOCE_lineHeight.WBF_int == 12 &&
		  v.TOCV_ext.TOCE_lineBLO.WBF_int == 10 && calcHeights >= 1);

	    CalcField(g, &v, "Hi Hi Hi", 20, 0);
	    CHECK(v.TOCV_ext.TOCE_nChars == 3 &&
		  v.TOCV_ext.TOCE_fieldWidth.WBF_int == 14 &&
		  v.TOCV_ext.TOCE_justWidth == 10 &&
		  v.TOCV_ext.TOCE_lineFlags == 0 &&
		  v.TOCV_ext.TOCE_nSpaces == 0);
	    CHECK(v.TOCV_ext.TOCE_lineHeight.WBF_int == 12);

	    CalcField(g, &v, "Hi Hi Hi", 20, TOCF_NO_WORD_WRAP);
	    CHECK(v.TOCV_ext.TOCE_nChars == 3 &&
		  v.TOCV_ext.TOCE_fieldWidth.WBF_int == 14);
	    CalcField(g, &v, "HiHiHiHi", 20, 0);	/* one word: cut */
	    CHECK(v.TOCV_ext.TOCE_nChars == 3 &&
		  v.TOCV_ext.TOCE_fieldWidth.WBF_int == 17);
	    CalcField(g, &v, "HHHH", 5, 0);	/* a character too wide */
	    CHECK(v.TOCV_ext.TOCE_nChars == 1);

	    CalcField(g, &v, "Hi\tH", 100, 0);
	    CHECK(v.TOCV_ext.TOCE_nChars == 2 &&
		  v.TOCV_ext.TOCE_fieldWidth.WBF_int == 10 &&
		  !(v.TOCV_ext.TOCE_flags & TOCF_LINE_TERMINATED) &&
		  v.TOCV_ext.TOCE_lineFlags == 0);
	    CalcField(g, &v, "Hi\rH", 100, 0);
	    CHECK(v.TOCV_ext.TOCE_nChars == 3 &&
		  v.TOCV_ext.TOCE_justWidth == 10 &&
		  v.TOCV_ext.TOCE_lineFlags == (0x4000 | 0x2000));
	    CalcField(g, &v, "Hi-Hi", 20, 0);	/* at the hard hyphen */
	    CHECK(v.TOCV_ext.TOCE_nChars == 3);

	    /* the character nearest a position: past its middle the
	     * next one */
	    memset(&p, 0, sizeof(p));
	    calcText = "Hi Hi";
	    p.GTPL_style.TMS_styleCallBack = CalcStyle;
	    CHECK(GrTextPosition(g, &p, 5, 8, &pos) == 1 && pos == 7);
	    CHECK(GrTextPosition(g, &p, 5, 9, &pos) == 2 && pos == 10);
	    CHECK(GrTextPosition(g, &p, 5, 3, &pos) == 0 && pos == 0);
	    CHECK(GrTextPosition(g, &p, 5, 1000, &pos) == 5 && pos == 24);
	    CHECK(GrTextPosition(g, &p, 2, 1000, &pos) == 2 && pos == 10);
	    CHECK(GrTextPosition(g, &p, 0, 5, &pos) == 0 && pos == 0);
	}
    }

    /* TrueType: the driver found Cooper Black in USERDATA/FONT/TTF (the
     * default font driver, truetype.geo); its "I" at 40 point is a
     * black bar, built when drawn */
    {
	FontEnumStruct fes[4];
	FontID id;
	word n, x, y, black = 0, white = 0;

	n = GrEnumFonts(fes, 4, FEF_OUTLINES, 0);
	CHECK(n == 1);
	id = n ? fes[0].FES_ID : FID_INVALID;
	ttFont = id;
	CHECK(n && !strcmp(fes[0].FES_name, "Cooper* Black"));
	CHECK(GrCheckFontAvailName(FEF_OUTLINES, 0, "Cooper* Black") == id);
	GrSetFont(g, id, 40UL << 16);
	CHECK(GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) >= 36 &&
	      GrFontMetrics(g, GFMI_HEIGHT_ROUNDED) <= 60);
	CHECK(GrCharWidth(g, 'I') > (8UL << 16) &&
	      GrCharWidth(g, 'I') < (30UL << 16));
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 99, 79);
	GrDrawText(g, 5, 5, "I", 0);
	for (y = 25; y < 85; y++)
	    for (x = 25; x < 55; x++) {
		black += Pixel(x, y) == BLACK;
		white += Pixel(x, y) == WHITE;
	    }
	CHECK(black >= 250 && black <= 450 && black + white == 60 * 30);
	CHECK(Pixel(22, 50) == WHITE && Pixel(60, 50) == WHITE);

	/* the "I" in a path: its outline from the driver (DR_FONT_GEN_PATH),
	 * filled about where the text was drawn; the pen after it */
	{
	    word red = 0, both = 0;
	    XYValueAsDWord cp;
	    byte *seen = calloc(60 * 30, 1);
	    for (y = 25; y < 85; y++)
		for (x = 25; x < 55; x++)
		    if (seen && Pixel(x, y) == BLACK)
			seen[(y - 25) * 30 + (x - 25)] = 1;
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 99, 79);
	    GrBeginPath(g, PCT_REPLACE);
	    GrDrawText(g, 5, 5, "I", 0);
	    GrEndPath(g);
	    CHECK(Pixel(40, 50) == WHITE);	/* nothing drawn yet */
	    SetCol(g, RED);
	    GrMoveTo(g, 0, 0);
	    GrFillPath(g, WINDING);
	    for (y = 25; y < 85; y++)
		for (x = 25; x < 55; x++)
		    if (Pixel(x, y) == RED) {
			red++;
			both += seen && seen[(y - 25) * 30 + (x - 25)];
		    }
	    CHECK(red >= 250 && red <= 450 && both * 10 >= red * 8);
	    CHECK(Pixel(22, 50) == WHITE && Pixel(60, 50) == WHITE);
	    free(seen);
	    /* the pen while defining: after the text (GrEndPath restores
	     * the GState, and so the pen) */
	    GrBeginPath(g, PCT_REPLACE);
	    GrDrawText(g, 5, 5, "II", 0);
	    cp = GrGetCurPos(g);
	    CHECK(DWORD_X(cp) == 5 + (sword) (GrTextWidth(g, "II", 0)) &&
		  DWORD_Y(cp) == 5);
	    GrEndPath(g);
	    GrBeginPath(g, PCT_NULL);
	}
	/* GrGetTextBounds: the box of the characters from the driver's
	 * metrics, about the ink of the text */
	{
	    Rectangle tb;
	    int il = 999, it = 999, ir = -1, ib = -1;
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 99, 79);
	    GrDrawText(g, 5, 5, "II", 0);
	    for (y = 20; y < 100; y++)
		for (x = 20; x < 120; x++)
		    if (Pixel(x, y) == BLACK) {
			if (x < il) il = x;
			if (x > ir) ir = x;
			if (y < it) it = y;
			if (y > ib) ib = y;
		    }
	    CHECK(!GrGetTextBounds(g, "II", 5, 5, 0, &tb));
	    CHECK(abs(tb.R_left + 20 - il) <= 2 &&
		  abs(tb.R_right + 20 - (ir + 1)) <= 2 &&
		  abs(tb.R_top + 20 - it) <= 2 &&
		  abs(tb.R_bottom + 20 - (ib + 1)) <= 2);
	    /* one character of the two; from the baseline */
	    {
		Rectangle t1, tbase;
		CHECK(!GrGetTextBounds(g, "II", 5, 5, 1, &t1));
		CHECK(t1.R_left == tb.R_left && t1.R_top == tb.R_top &&
		      t1.R_right < tb.R_right - 8);
		GrSetTextMode(g, TM_DRAW_BASE, 0);
		CHECK(!GrGetTextBounds(g, "II", 5, 5, 0, &tbase));
		GrSetTextMode(g, 0, TM_DRAW_BASE);
		CHECK(tbase.R_left == tb.R_left &&
		      abs((tbase.R_bottom - tbase.R_top) -
			  (tb.R_bottom - tb.R_top)) <= 1 &&
		      tbase.R_bottom <= 5 + 2 && tbase.R_top < 5 - 20);
	    }
	}
	GrSetFont(g, FID_BERKELEY, 10UL << 16);
    }

    /* GrGetTextBounds of a bitmap font: the font's height and the text's
     * width; GrGetCharInfo; GrGetInfo, GrGetGStringHandle */
    {
	Rectangle tb;
	word wd[4];
	WindowHandle wh = 0;
	XYValueAsDWord cp;
	CHECK(!GrGetTextBounds(g, "AB", 5, 5, 0, &tb));
	CHECK(tb.R_left == 5 && tb.R_top == 5 &&
	      tb.R_right == 5 + (sword) GrTextWidth(g, "AB", 0) &&
	      tb.R_bottom - tb.R_top ==
	      (sword) GrFontMetrics(g, GFMI_HEIGHT_ROUNDED));
	CHECK(!(GrGetCharInfo(g, 'A') & CI_NO_DATA) &&
	      (GrGetCharInfo(g, 1) & CI_NO_DATA));
	GrSetPrivateData(g, 1, 2, 3, 4);
	GrGetInfo(g, GIT_PRIVATE_DATA, wd);
	CHECK(wd[0] == 1 && wd[1] == 2 && wd[2] == 3 && wd[3] == 4);
	GrGetInfo(g, GIT_WINDOW, &wh);
	CHECK(wh == a);
	cp = GrGetCurPos(g);
	GrMoveTo(g, 7, 9);
	GrGetInfo(g, GIT_PEN_POS, wd);
	CHECK(wd[0] == 7 && wd[1] == 9);
	GrMoveTo(g, DWORD_X(cp), DWORD_Y(cp));
	CHECK(GrGetGStringHandle(g) == 0);
    }

    /* right to left text: the characters from the last to the first,
     * ending at the position; the pen moves left */
    {
	word w = GrTextWidth(g, "AB", 0), x, y, same = 0, ink = 0;
	unsigned long *ltr = malloc(40 * 20 * sizeof(unsigned long));
	XYValueAsDWord cp;
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 99, 79);
	GrDrawText(g, 5, 5, "BA", 0);
	for (y = 0; y < 20; y++)
	    for (x = 0; x < 40; x++) {
		ltr[y * 40 + x] = Pixel(25 + x, 25 + y);
		ink += ltr[y * 40 + x] == BLACK;
	    }
	GrFillRect(g, 0, 0, 99, 79);
	GrSetTextDirection(g, TD_RIGHT_TO_LEFT);
	GrDrawText(g, 5 + (sword) w, 5, "AB", 0);
	cp = GrGetCurPos(g);
	GrSetTextDirection(g, TD_LEFT_TO_RIGHT);
	for (y = 0; y < 20; y++)
	    for (x = 0; x < 40; x++)
		same += Pixel(25 + x, 25 + y) == ltr[y * 40 + x];
	CHECK(ink > 20 && same == 40 * 20);
	CHECK(DWORD_X(cp) == 5 && DWORD_Y(cp) == 5);
	free(ltr);
    }

    /* exclusive access to the video driver: what other GStates draw
     * is not done; its bounds come back to be invalidated */
    {
	GStateHandle g2 = GrCreateState(a);
	Rectangle r;
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 99, 79);
	CHECK(GrGetExclusive(drv) == 0);
	GrGrabExclusive(drv, g);
	CHECK(GrGetExclusive(drv) == g);
	SetCol(g2, RED);
	GrFillRect(g2, 10, 10, 20, 20);
	CHECK(Pixel(35, 35) == WHITE);
	SetCol(g, BLUE);
	GrFillRect(g, 50, 10, 60, 20);
	CHECK(Pixel(75, 35) == BLUE);
	GrReleaseExclusive(drv, g, &r);
	CHECK(GrGetExclusive(drv) == 0);
	CHECK(r.R_left == 30 && r.R_top == 30 && r.R_right >= 39 &&
	      r.R_right <= 40 && r.R_bottom >= 39 && r.R_bottom <= 40);
	GrGrabExclusive(drv, g);
	GrReleaseExclusive(drv, g, &r);
	CHECK(r.R_left == -1 && r.R_top == -1 && r.R_right == -1 &&
	      r.R_bottom == -1);
	GrDestroyState(g2);
    }

    /* graphics strings: recorded into a chunk as the DOS16 elements,
     * played at a position (the transformation moved there and back),
     * in parts (GSC_OUTPUT), from a pointer, copied byte for byte into
     * a huge array and a file (the metafile header first), parsed */
    {
	static const byte expect[] = {
	    GR_SET_AREA_COLOR, 0xff, 0, 0,
	    GR_FILL_RECT, 0, 0, 0, 0, 10, 0, 10, 0,
	    GR_SET_LINE_COLOR, 0, 0xff, 0,
	    GR_DRAW_LINE, 0, 0, 20, 0, 20, 0, 20, 0,
	    GR_DRAW_TEXT, 0, 0, 25, 0, 2, 0, 'H', 'i',
	    GR_END_GSTRING
	};
	static const byte blueBox[] = {		/* as goc writes one */
	    GR_SET_AREA_COLOR, 0, 0, 0xff,
	    GR_FILL_RECT, 0, 0, 0, 0, 4, 0, 4, 0,
	    GR_END_GSTRING
	};
	MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	GStateHandle gs, ld, lp, vs, lv, fs, lf;
	VMFileHandle vm;
	VMBlockHandle vb = 0;
	FileHandle f;
	TransMatrix tm;
	byte buf[32];
	const byte *p;
	word ch = 0, last = 0xffff, n = 0, k;
	dword pos;

	/* a text direction: GR_SET_TEXT_DIRECTION and the byte; the
	 * GState's graphics string */
	{
	    word tc = 0;
	    GStateHandle td = GrCreateGString(blk, GST_CHUNK, &tc);
	    const byte *tp;
	    CHECK(GrGetGStringHandle(td) != 0);
	    GrSetTextDirection(td, TD_RIGHT_TO_LEFT);
	    CHECK(GrEndGString(td) == GSET_NO_ERROR);
	    GrDestroyGString(td, 0, GSKT_LEAVE_DATA);
	    MemLock(blk);
	    tp = LMemDerefHandles(blk, tc);
	    CHECK(LMemGetChunkSizeHandles(blk, tc) == 3 &&
		  tp[0] == GR_SET_TEXT_DIRECTION && tp[1] == TD_RIGHT_TO_LEFT &&
		  tp[2] == GR_END_GSTRING);
	    MemUnlock(blk);
	    LMemFreeHandles(blk, tc);
	}
	gs = GrCreateGString(blk, GST_CHUNK, &ch);
	CHECK(gs && ch);
	GrSetAreaColor(gs, CF_RGB, 0xff, 0, 0);
	GrFillRect(gs, 0, 0, 10, 10);
	GrSetLineColor(gs, CF_RGB, 0, 0xff, 0);
	GrDrawLine(gs, 0, 20, 20, 20);
	GrDrawText(gs, 0, 25, "Hi", 0);
	CHECK(GrEndGString(gs) == GSET_NO_ERROR);
	GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	MemLock(blk);
	p = LMemDerefHandles(blk, ch);
	CHECK(LMemGetChunkSizeHandles(blk, ch) == sizeof(expect) &&
	      !memcmp(p, expect, sizeof(expect)));
	MemUnlock(blk);

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	ld = GrLoadGString(blk, GST_CHUNK, ch);
	CHECK(GrDrawGString(g, ld, 30, 10, 0, &last) == GSRT_COMPLETE &&
	      last == GR_END_GSTRING);
	CHECK(Pixel(50, 30) == RED && Pixel(59, 39) == RED &&
	      Pixel(60, 30) == WHITE && Pixel(50, 40) == WHITE);
	CHECK(Pixel(55, 50) == GREEN && Pixel(55, 51) == WHITE);
	CHECK(Pixel(50, 57) == BLACK);			/* the H */
	GrGetTransform(g, &tm);
	CHECK(tm.TM_e31.DWF_int == 0 && tm.TM_e32.DWF_int == 0);

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(GrDrawGString(g, ld, 10, 10, GSC_OUTPUT, &last) == GSRT_OUTPUT &&
	      last == GR_FILL_RECT && Pixel(30, 30) == WHITE);
	CHECK(GrDrawGStringAtCP(g, ld, GSC_OUTPUT, &last) == GSRT_OUTPUT &&
	      last == GR_DRAW_LINE && Pixel(30, 30) == RED &&
	      Pixel(35, 50) == WHITE);
	CHECK(GrDrawGStringAtCP(g, ld, 0, &last) == GSRT_COMPLETE &&
	      Pixel(35, 50) == GREEN);
	GrGetTransform(g, &tm);
	CHECK(tm.TM_e31.DWF_int == 0 && tm.TM_e32.DWF_int == 0);

	CHECK(GrGetGStringElement(g, ld, sizeof(buf), buf, &n) ==
	      GR_SET_AREA_COLOR && n == 4 && buf[1] == 0xff);
	GrSetGStringPos(ld, GSSPT_SKIP_1, 0);
	CHECK(GrGetGStringElement(g, ld, sizeof(buf), buf, &n) ==
	      GR_FILL_RECT && n == 9);
	GrSetGStringPos(ld, GSSPT_RELATIVE, 3);
	CHECK(GrGetGStringElement(g, ld, sizeof(buf), buf, &n) ==
	      GR_DRAW_TEXT && n == 9);
	GrSetGStringPos(ld, GSSPT_BEGINNING, 0);
	nOutput = 0;
	GrParseGString(0, ld, GSC_OUTPUT, CountOutput);
	CHECK(nOutput == 3);
	GrSetGStringPos(ld, GSSPT_BEGINNING, 0);

	lp = GrLoadGStringPtr(blueBox);
	CHECK(GrDrawGString(g, lp, 60, 60, 0, NULL) == GSRT_COMPLETE &&
	      Pixel(80, 80) == BLUE && Pixel(83, 83) == BLUE &&
	      Pixel(84, 80) == WHITE);
	GrDestroyGString(lp, g, GSKT_LEAVE_DATA);

	/* a huge array: an element each */
	FileSetStandardPath(SP_TOP);
	vm = VMOpen("GS.VM", 0, VMO_CREATE_TRUNCATE, 0);
	CHECK(vm != 0);
	vs = GrCreateGString(vm, GST_VMEM, &vb);
	CHECK(vs && vb);
	CHECK(GrCopyGString(ld, vs, 0) == GSRT_COMPLETE);
	CHECK(GrEndGString(vs) == GSET_NO_ERROR);
	GrDestroyGString(vs, 0, GSKT_LEAVE_DATA);
	CHECK(HugeArrayGetCount(vm, vb) == 6);
	for (k = 0, pos = 0; k < 6; k++) {
	    void *e;
	    word size;
	    HugeArrayLock(vm, vb, k, &e, &size);
	    CHECK(e && pos + size <= sizeof(expect) &&
		  !memcmp(e, expect + pos, size));
	    pos += size;
	    if (e)
		HugeArrayUnlock(e);
	}
	CHECK(pos == sizeof(expect));
	lv = GrLoadGString(vm, GST_VMEM, vb);
	GrSetGStringPos(lv, GSSPT_RELATIVE, 4);
	CHECK(GrGetGStringElement(g, lv, sizeof(buf), buf, &n) ==
	      GR_DRAW_TEXT && n == 9);
	GrSetGStringPos(lv, GSSPT_BEGINNING, 0);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(GrDrawGString(g, lv, 0, 0, 0, NULL) == GSRT_COMPLETE &&
	      Pixel(20, 20) == RED && Pixel(25, 40) == GREEN);
	GrDestroyGString(lv, g, GSKT_KILL_DATA);
	CHECK(VMClose(vm, FALSE) == 0);

	/* a file: the metafile header, then the elements */
	f = FileCreate("GS.MF", FILE_CREATE_TRUNCATE | FCF_NATIVE |
		       FILE_ACCESS_RW, 0);
	CHECK(f != 0);
	fs = GrCreateGString(f, GST_STREAM, NULL);
	CHECK(GrCopyGString(ld, fs, 0) == GSRT_COMPLETE);
	CHECK(GrEndGString(fs) == GSET_NO_ERROR);
	GrDestroyGString(fs, 0, GSKT_LEAVE_DATA);
	FilePos(f, 0, FILE_POS_START);
	CHECK(FileRead(f, buf, 20, FALSE) == 20 && buf[0] == GR_COMMENT &&
	      buf[1] == 17 && !memcmp(buf + 3, "GEOS METAFILE 2.0", 17));
	FilePos(f, 0, FILE_POS_START);
	lf = GrLoadGString(f, GST_STREAM, 0);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(GrDrawGString(g, lf, 40, 0, 0, NULL) == GSRT_COMPLETE &&
	      Pixel(60, 20) == RED && Pixel(65, 40) == GREEN &&
	      Pixel(60, 47) == BLACK);
	GrDestroyGString(lf, g, GSKT_LEAVE_DATA);
	FileClose(f, FALSE);

	/* a text field: one element with its runs (the callback once per
	 * run for it, again to draw); played from a chunk and from a
	 * file, bounded as text */
	{
	    static const byte head[] = {
		GR_DRAW_TEXT_FIELD, 3, 0, 0, 5, 0, 0, 5, 0, 0, 0, 0,
		0xff, 0xff, HF_AUTO_HYPHEN
	    };
	    GDF_vars v;
	    word fc = 0, sz;
	    GStateHandle fg, fl;
	    RectDWord rd;

	    fg = GrCreateGString(blk, GST_CHUNK, &fc);
	    FieldVars(&v, 5, 0xffff, HF_AUTO_HYPHEN);
	    fieldCalls = fieldFirsts = 0;
	    GrDrawTextField(fg, &v);
	    CHECK(fieldCalls == 4 && fieldFirsts == 1);
	    CHECK(GrEndGString(fg) == GSET_NO_ERROR);
	    GrDestroyGString(fg, 0, GSKT_LEAVE_DATA);
	    MemLock(blk);
	    p = LMemDerefHandles(blk, fc);
	    sz = LMemGetChunkSizeHandles(blk, fc);
	    CHECK(sz == 15 + 26 + 2 + 26 + 1 + 1 &&
		  !memcmp(p, head, sizeof(head)));
	    CHECK(p[15] == 2 && p[16] == 0 && p[17 + 0] == 0 &&
		  p[17 + 4] == SDM_100 && p[17 + 14] == (byte) FID_BERKELEY &&
		  p[17 + 15] == (byte) (FID_BERKELEY >> 8) &&
		  p[17 + 17] == 10 && p[41] == 'H' && p[42] == 'i');
	    CHECK(p[43] == 1 && p[45] == 0xff && p[45 + 7] == TS_UNDERLINE &&
		  p[69] == 'H' && p[70] == GR_END_GSTRING);
	    MemUnlock(blk);

	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 80, 80);
	    fl = GrLoadGString(blk, GST_CHUNK, fc);
	    fieldCalls = 0;
	    CHECK(GrDrawGString(g, fl, 0, 0, 0, NULL) == GSRT_COMPLETE &&
		  fieldCalls == 0);
	    CHECK(Pixel(25, 27) == BLACK && Pixel(35, 27) == RED &&
		  Pixel(35, 36) == RED && Pixel(30, 36) == WHITE);
	    GrSetGStringPos(fl, GSSPT_BEGINNING, 0);
	    CHECK(GrGetGStringElement(g, fl, sizeof(buf), buf, &n) ==
		  GR_DRAW_TEXT_FIELD && n == sz - 1);
	    GrDestroyGString(fl, 0, GSKT_LEAVE_DATA);
	    GSBounds(blk, fc, 0, 0, &rd);
	    CHECK(rd.RD_left == 5 && rd.RD_top == 5 &&
		  rd.RD_right >= 22 && rd.RD_right <= 22 + 8 &&
		  rd.RD_bottom >= 16 && rd.RD_bottom <= 18);

	    f = FileCreate("GSF.MF", FILE_CREATE_TRUNCATE | FCF_NATIVE |
			   FILE_ACCESS_RW, 0);
	    fs = GrCreateGString(f, GST_STREAM, NULL);
	    fl = GrLoadGString(blk, GST_CHUNK, fc);
	    CHECK(GrCopyGString(fl, fs, 0) == GSRT_COMPLETE);
	    GrDestroyGString(fl, 0, GSKT_LEAVE_DATA);
	    CHECK(GrEndGString(fs) == GSET_NO_ERROR);
	    GrDestroyGString(fs, 0, GSKT_LEAVE_DATA);
	    FilePos(f, 0, FILE_POS_START);
	    lf = GrLoadGString(f, GST_STREAM, 0);
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 80, 80);
	    CHECK(GrDrawGString(g, lf, 20, 0, 0, NULL) == GSRT_COMPLETE &&
		  Pixel(45, 27) == BLACK && Pixel(55, 27) == RED &&
		  Pixel(55, 36) == RED);
	    GrDestroyGString(lf, g, GSKT_LEAVE_DATA);
	    FileClose(f, FALSE);
	    LMemFreeHandles(blk, fc);
	    GrSetTextStyle(g, 0, TS_UNDERLINE);
	    GrSetTextColor(g, CF_RGB, 0, 0, 0);
	}

	/* elements that point at their data: text and a bitmap by offset
	 * from the string's start (GST_PTR) and by optr (a chunk);
	 * drawn and bounded as the elements they stand for */
	{
	    static byte ps[64];
	    ChunkHandle tc;
	    optr to;
	    GStateHandle pl;
	    RectDWord rd;
	    word k2 = 0, i;

	    MemLock(blk);
	    tc = LMemAlloc(blk, 2);
	    memcpy(LMemDerefHandles(blk, tc), "H", 2);
	    MemUnlock(blk);
	    to = ConstructOptr(blk, tc);
	    ps[k2++] = GR_DRAW_TEXT_PTR;		/* "Hi" at 0, 25 */
	    ps[k2++] = 0; ps[k2++] = 0; ps[k2++] = 25; ps[k2++] = 0;
	    ps[k2++] = 40; ps[k2++] = 0;
	    ps[k2++] = GR_DRAW_TEXT_OPTR;		/* "H" at 40, 25 */
	    ps[k2++] = 40; ps[k2++] = 0; ps[k2++] = 25; ps[k2++] = 0;
	    for (i = 0; i < 8; i++)
		ps[k2++] = (byte) (to >> (8 * i));
	    ps[k2++] = GR_DRAW_BITMAP_PTR;		/* at 0, 50 */
	    ps[k2++] = 0; ps[k2++] = 0; ps[k2++] = 50; ps[k2++] = 0;
	    ps[k2++] = 44; ps[k2++] = 0;
	    ps[k2++] = GR_END_GSTRING;
	    CHECK(k2 <= 40);
	    memcpy(ps + 40, "Hi", 3);
	    {				/* 16 x 2, monochrome */
		static const byte bm[] = { 16, 0, 2, 0, BMC_UNCOMPACTED,
					   BMF_MONO, 0xf0, 0x0f, 0x80, 0x01 };
		memcpy(ps + 44, bm, sizeof(bm));
	    }

	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 80, 80);
	    pl = GrLoadGStringPtr(ps);
	    CHECK(GrDrawGString(g, pl, 0, 0, 0, NULL) == GSRT_COMPLETE);
	    CHECK(Pixel(20, 47) == BLACK && Pixel(27, 47) == BLACK &&
		  Pixel(60, 47) == BLACK && Pixel(59, 47) == WHITE);
	    CHECK(Pixel(20, 70) == BLACK && Pixel(24, 70) == WHITE &&
		  Pixel(35, 71) == BLACK);
	    GrSetGStringPos(pl, GSSPT_BEGINNING, 0);
	    GrGetGStringBoundsDWord(pl, 0, 0, &rd);
	    CHECK(rd.RD_left == 0 && rd.RD_top == 25 && rd.RD_right >= 47 &&
		  rd.RD_bottom == 52);
	    GrDestroyGString(pl, 0, GSKT_LEAVE_DATA);
	    LMemFreeHandles(blk, tc);
	}

	/* palettes: the window's own, mapped to, copied out; recorded
	 * and played */
	{
	    static const RGBValue two[2] = { {10, 20, 30}, {40, 50, 60} };
	    static const byte pexpect[] = {
		GR_CREATE_PALETTE,
		GR_SET_PALETTE_ENTRY, 200, 0, 7, 8, 9,
		GR_SET_PALETTE, 100, 2, 0, 10, 20, 30, 40, 50, 60,
		GR_END_GSTRING
	    };
	    MemHandle pm;
	    byte *pp;
	    Color idx = 0;
	    word pc = 0;
	    GStateHandle pg, pl;

	    CHECK(GrCreatePalette(g) != 0);
	    GrSetPaletteEntry(g, 200, 7, 8, 9);
	    GrSetPalette(g, two, 100, 2);
	    (void) GrMapColorRGB(g, 7, 8, 9, &idx);
	    CHECK(idx == 200);
	    pm = GrGetPalette(g, GPT_ACTIVE);
	    pp = MemLock(pm);
	    CHECK(pp[0] == 0 && pp[1] == 1 && pp[2 + 200 * 3] == 7 &&
		  pp[2 + 100 * 3] == 10 && pp[2 + 101 * 3 + 2] == 60 &&
		  pp[2 + 15 * 3] == 0xff);
	    MemFree(pm);
	    pm = GrGetPalette(g, GPT_DEFAULT);
	    pp = MemLock(pm);
	    CHECK(pp[2 + 100 * 3] != 10 || pp[2 + 100 * 3 + 1] != 20);
	    MemFree(pm);
	    GrDestroyPalette(g);
	    (void) GrMapColorRGB(g, 7, 8, 9, &idx);
	    CHECK(idx != 200);

	    pg = GrCreateGString(blk, GST_CHUNK, &pc);
	    (void) GrCreatePalette(pg);
	    GrSetPaletteEntry(pg, 200, 7, 8, 9);
	    GrSetPalette(pg, two, 100, 2);
	    CHECK(GrEndGString(pg) == GSET_NO_ERROR);
	    GrDestroyGString(pg, 0, GSKT_LEAVE_DATA);
	    MemLock(blk);
	    p = LMemDerefHandles(blk, pc);
	    CHECK(LMemGetChunkSizeHandles(blk, pc) == sizeof(pexpect) &&
		  !memcmp(p, pexpect, sizeof(pexpect)));
	    MemUnlock(blk);
	    pl = GrLoadGString(blk, GST_CHUNK, pc);
	    CHECK(GrDrawGString(g, pl, 0, 0, 0, NULL) == GSRT_COMPLETE);
	    GrDestroyGString(pl, 0, GSKT_LEAVE_DATA);
	    (void) GrMapColorRGB(g, 40, 50, 60, &idx);
	    CHECK(idx == 101);
	    GrDestroyPalette(g);
	    LMemFreeHandles(blk, pc);
	}
	FileSetStandardPath(SP_VIDEO_DRIVERS);

	GrDestroyGString(ld, g, GSKT_KILL_DATA);
	MemFree(blk);
    }

    /* paths: defined without drawing, filled (a square, its union with
     * an ellipse, an intersection), stroked, bounded, removed; filled
     * from a graphics string */
    {
	Rectangle rb;
	XYValueAsDWord cp;
	MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	word ch = 0;
	GStateHandle gs, ld;

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	SetCol(g, RED);
	CHECK(!GrTestPath(g, GPT_CURRENT));
	GrBeginPath(g, PCT_REPLACE);
	GrMoveTo(g, 10, 10);
	GrDrawLineTo(g, 50, 10);
	GrDrawLineTo(g, 50, 50);
	GrDrawLineTo(g, 10, 50);
	GrCloseSubPath(g);
	GrFillRect(g, 60, 60, 70, 70);	/* in the path, not drawn */
	GrEndPath(g);
	CHECK(Pixel(85, 85) == WHITE && Pixel(40, 40) == WHITE);
	CHECK(GrTestPath(g, GPT_CURRENT));
	GrMoveTo(g, 3, 4);
	GrFillPath(g, ODD_EVEN);
	CHECK(Pixel(30, 30) == RED && Pixel(60, 60) == RED &&
	      Pixel(28, 40) == WHITE && Pixel(75, 40) == WHITE &&
	      Pixel(85, 85) == RED && Pixel(60, 75) == WHITE);
	cp = GrGetCurPos(g);
	CHECK(DWORD_X(cp) == 3 && DWORD_Y(cp) == 4);

	/* a path defined while writing a graphics string goes into the
	 * string: played, it defines the path again */
	gs = GrCreateGString(blk, GST_CHUNK, &ch);
	GrBeginPath(gs, PCT_REPLACE);
	GrFillRect(gs, 10, 10, 40, 40);
	GrEndPath(gs);
	CHECK(GrTestPath(gs, GPT_CURRENT));
	GrFillPath(gs, ODD_EVEN);
	CHECK(GrEndGString(gs) == GSET_NO_ERROR);
	GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	ld = GrLoadGString(blk, GST_CHUNK, ch);
	{
	    byte buf[16];
	    word n = 0;
	    CHECK(GrGetGStringElement(g, ld, sizeof(buf), buf, &n) ==
		  GR_BEGIN_PATH && n == 5 && buf[1] == PCT_REPLACE);
	}
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_NULL);
	SetCol(g, GREEN);
	CHECK(GrDrawGString(g, ld, 0, 0, 0, NULL) == GSRT_COMPLETE);
	CHECK(Pixel(30, 30) == GREEN && Pixel(59, 59) == GREEN &&
	      Pixel(61, 61) == WHITE && Pixel(29, 45) == WHITE);
	CHECK(GrTestPath(g, GPT_CURRENT));
	GrDestroyGString(ld, 0, GSKT_KILL_DATA);

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_REPLACE);
	GrFillRect(g, 10, 10, 40, 40);
	GrEndPath(g);
	GrBeginPath(g, PCT_UNION);
	GrDrawEllipse(g, 30, 30, 70, 70);
	GrEndPath(g);
	SetCol(g, BLUE);
	GrFillPath(g, WINDING);
	CHECK(Pixel(35, 35) == BLUE && Pixel(70, 70) == BLUE &&
	      Pixel(58, 32) == BLUE && Pixel(88, 38) == WHITE &&
	      Pixel(25, 85) == WHITE);
	CHECK(!GrGetPathBounds(g, GPT_CURRENT, &rb) && rb.R_left == 10 &&
	      rb.R_top == 10 && rb.R_right >= 69 && rb.R_right <= 71 &&
	      rb.R_bottom >= 69 && rb.R_bottom <= 71);
	CHECK(GrTestPointInPath(g, 20, 20, WINDING) &&
	      GrTestPointInPath(g, 60, 60, WINDING) &&
	      !GrTestPointInPath(g, 70, 15, WINDING) &&
	      !GrTestPointInPath(g, 5, 5, WINDING));
	{
	    MemHandle rh = GrGetPathRegion(g, WINDING), ph;
	    word *rp;
	    CHECK(rh != 0);
	    if (rh) {			/* device: A is at 20,20 */
		rp = MemLock(rh);
		CHECK(rp[0] == 30 && rp[1] == 30 && rp[2] >= 89 &&
		      rp[2] <= 91);
		MemFree(rh);
	    }
	    /* the path as a graphics string, played back into the
	     * GState: the same path again */
	    ph = GrGetPath(g, GPT_CURRENT);
	    CHECK(ph != 0);
	    if (ph) {
		GStateHandle pg = GrLoadGStringPtr(MemLock(ph));
		GrBeginPath(g, PCT_NULL);
		CHECK(!GrTestPath(g, GPT_CURRENT));
		CHECK(GrDrawGString(g, pg, 0, 0, 0, NULL) == GSRT_COMPLETE);
		GrDestroyGString(pg, 0, GSKT_LEAVE_DATA);
		MemFree(ph);
		CHECK(!GrGetPathBounds(g, GPT_CURRENT, &rb) &&
		      rb.R_left == 10 && rb.R_top == 10 &&
		      rb.R_right >= 69 && rb.R_right <= 71 &&
		      GrTestPointInPath(g, 20, 20, WINDING));
	    }
	}

	/* a GState without a window (GeoWrite's wrap regions, print
	 * gstrings): the path region in its own coordinates, the mask
	 * bounds those of its clip paths */
	{
	    GStateHandle n = GrCreateState(0);
	    MemHandle rh;
	    RectDWord md;
	    word *rp;

	    CHECK(GrGetMaskBoundsDWord(n, &md) &&
		  md.RD_left == (sdword) 0x80000000UL &&
		  md.RD_bottom == 0x7fffffffL);
	    GrSetClipRect(n, PCT_REPLACE, 5, 6, 200, 300);
	    CHECK(GrGetMaskBoundsDWord(n, &md) && md.RD_left == 5 &&
		  md.RD_top == 6 && md.RD_right == 200 &&
		  md.RD_bottom == 300);
	    GrSetWinClipRect(n, PCT_REPLACE, 100, 0, 400, 50);
	    CHECK(GrGetMaskBoundsDWord(n, &md) && md.RD_left == 100 &&
		  md.RD_top == 6 && md.RD_right == 200 &&
		  md.RD_bottom == 50);
	    GrSetWinClipRect(n, PCT_REPLACE, 300, 0, 400, 50);
	    CHECK(!GrGetMaskBoundsDWord(n, &md));

	    GrApplyTranslation(n, 5L << 16, 0);
	    GrBeginPath(n, PCT_REPLACE);
	    GrFillRect(n, 10, 20, 40, 60);
	    GrEndPath(n);
	    rh = GrGetPathRegion(n, WINDING);
	    CHECK(rh != 0);
	    if (rh) {
		rp = MemLock(rh);
		CHECK(rp[0] == 15 && rp[1] == 20 && rp[2] >= 43 &&
		      rp[2] <= 45 && rp[3] >= 58 && rp[3] <= 60);
		MemFree(rh);
	    }
	    CHECK(GrTestPointInPath(n, 12, 30, WINDING) &&
		  !GrTestPointInPath(n, 50, 30, WINDING));
	    GrDestroyState(n);
	}

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_REPLACE);
	GrFillRect(g, 10, 10, 50, 50);
	GrEndPath(g);
	GrBeginPath(g, PCT_INTERSECTION);
	GrFillRect(g, 30, 30, 70, 70);
	GrEndPath(g);
	SetCol(g, GREEN);
	GrFillPath(g, ODD_EVEN);
	CHECK(Pixel(60, 60) == GREEN && Pixel(40, 40) == WHITE &&
	      Pixel(80, 80) == WHITE);

	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_REPLACE);
	GrDrawRect(g, 10, 10, 40, 40);
	GrEndPath(g);
	SetCol(g, RED);
	GrDrawPath(g);
	CHECK(Pixel(30, 45) == RED && Pixel(45, 30) == RED &&
	      Pixel(45, 45) == WHITE && Pixel(60, 45) == RED);

	/* a rounded rectangle and a 3-point arc (a chord) in a path */
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_REPLACE);
	GrFillRoundRect(g, 10, 10, 50, 50, 10);
	GrEndPath(g);
	SetCol(g, RED);
	GrFillPath(g, ODD_EVEN);	/* device: A is at 20,20 */
	CHECK(Pixel(50, 50) == RED && Pixel(50, 31) == RED &&
	      Pixel(31, 31) == WHITE && Pixel(68, 68) == WHITE);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	{
	    ThreePointArcParams tp;
	    memset(&tp, 0, sizeof(tp));
	    tp.TPAP_close = ACT_CHORD;
	    tp.TPAP_point1.PF_x.WWF_int = 10;
	    tp.TPAP_point1.PF_y.WWF_int = 30;
	    tp.TPAP_point2.PF_x.WWF_int = 30;
	    tp.TPAP_point2.PF_y.WWF_int = 10;
	    tp.TPAP_point3.PF_x.WWF_int = 50;
	    tp.TPAP_point3.PF_y.WWF_int = 30;
	    GrBeginPath(g, PCT_REPLACE);
	    GrFillArc3Point(g, &tp);
	    GrEndPath(g);
	}
	SetCol(g, RED);
	GrFillPath(g, ODD_EVEN);
	CHECK(Pixel(50, 40) == RED && Pixel(50, 60) == WHITE &&
	      Pixel(32, 32) == WHITE);

	/* the stroked rectangle again */
	GrBeginPath(g, PCT_REPLACE);
	GrDrawRect(g, 10, 10, 40, 40);
	GrEndPath(g);

	/* a path filled by a graphics string */
	gs = GrCreateGString(blk, GST_CHUNK, &ch);
	GrSetAreaColor(gs, CF_RGB, 0, 0, 0xff);
	GrFillPath(gs, ODD_EVEN);
	GrEndGString(gs);
	GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	ld = GrLoadGString(blk, GST_CHUNK, ch);
	CHECK(GrDrawGString(g, ld, 0, 0, 0, NULL) == GSRT_COMPLETE &&
	      Pixel(30, 45) == BLUE && Pixel(45, 45) == BLUE);
	GrDestroyGString(ld, g, GSKT_KILL_DATA);
	MemFree(blk);

	GrBeginPath(g, PCT_NULL);
	CHECK(!GrTestPath(g, GPT_CURRENT) &&
	      GrGetPathBounds(g, GPT_CURRENT, &rb));
    }

    /* clip rectangles and clip paths: the mask of the window (A at
     * 20,20 on the screen) */
    {
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrSetClipRect(g, PCT_REPLACE, 20, 20, 40, 40);
	CHECK(GrTestPath(g, GPT_CLIP));
	GrApplyTranslation(g, MakeWWFixed(5), MakeWWFixed(0));
	SetCol(g, RED);
	GrFillRect(g, -5, 0, 75, 80);	/* the clip stays where it was */
	GrSetNullTransform(g);
	CHECK(Pixel(50, 50) == RED && Pixel(41, 41) == RED &&
	      Pixel(35, 50) == WHITE && Pixel(50, 65) == WHITE &&
	      Pixel(80, 80) == WHITE);

	GrSaveState(g);
	GrBeginPath(g, PCT_REPLACE);
	GrDrawEllipse(g, 30, 0, 80, 50);
	GrEndPath(g);
	GrSetClipPath(g, PCT_INTERSECTION, ODD_EVEN);
	SetCol(g, BLUE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(55, 45) == BLUE && Pixel(42, 42) == RED &&
	      Pixel(80, 50) == WHITE);
	GrRestoreState(g);		/* the clip rectangle alone again */
	SetCol(g, GREEN);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(42, 42) == GREEN && Pixel(80, 50) == WHITE);

	/* the window clip path is a second one: the mask is in both */
	GrSetWinClipRect(g, PCT_REPLACE, 30, 30, 70, 70);
	SetCol(g, BLUE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(55, 55) == BLUE && Pixel(45, 45) == GREEN &&
	      Pixel(85, 85) == WHITE);
	{
	    MemHandle rh = GrGetClipRegion(g, ODD_EVEN);
	    word *rp;
	    CHECK(rh != 0);
	    if (rh) {			/* 40..60 AND 50..90 */
		rp = MemLock(rh);
		CHECK(rp[0] == 50 && rp[1] == 50 && rp[2] >= 59 &&
		      rp[2] <= 60);
		MemFree(rh);
	    }
	}
	GrSetWinClipRect(g, PCT_NULL, 0, 0, 0, 0);
	GrSetClipPath(g, PCT_NULL, ODD_EVEN);
	CHECK(!GrTestPath(g, GPT_CLIP) && !GrTestPath(g, GPT_WIN_CLIP));
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(70, 70) == WHITE && Pixel(50, 50) == WHITE);
    }

    /* area and text patterns: the figure made a clip path, the pattern
     * drawn in it (A at 20,20 on the screen) */
    {
	GraphicPattern gp;
	MemHandle cust = 0;
	word csize = 0;
	static union { Bitmap b; byte raw[16]; } tile;
	static union { HatchPattern hp; byte raw[64]; } dashed;
	HatchLine *hl;
	HatchDash *hd;
	XYValueAsDWord cp;

	/* the DOS16 layout, as graphics strings carry it */
	CHECK(sizeof(HatchPattern) == 2 && sizeof(HatchLine) == 26 &&
	      sizeof(HatchDash) == 8);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	SetCol(g, RED);
	gp.HP_type = PT_SYSTEM_HATCH;
	gp.HP_data = SH_HORIZONTAL;
	GrSetAreaPattern(g, gp);
	GrFillRect(g, 10, 10, 50, 50);	/* lines at y = 12, 16, ... */
	CHECK(Pixel(40, 32) == RED && Pixel(40, 36) == RED &&
	      Pixel(40, 33) == WHITE && Pixel(40, 34) == WHITE &&
	      Pixel(25, 32) == WHITE && Pixel(75, 32) == WHITE &&
	      Pixel(40, 76) == WHITE);
	cp = GrGetCurPos(g);
	CHECK(DWORD_X(cp) == 10 && DWORD_Y(cp) == 10);
	CHECK(!GrTestPath(g, GPT_CURRENT) && !GrTestPath(g, GPT_CLIP));
	gp = GrGetAreaPattern(g, NULL, NULL);
	CHECK(gp.HP_type == PT_SYSTEM_HATCH && gp.HP_data == SH_HORIZONTAL);

	/* vertical in an ellipse */
	SetCol(g, WHITE);
	gp.HP_type = PT_SOLID;
	GrSetAreaPattern(g, gp);
	GrFillRect(g, 0, 0, 80, 80);
	gp.HP_type = PT_SYSTEM_HATCH;
	gp.HP_data = SH_VERTICAL;
	GrSetAreaPattern(g, gp);
	SetCol(g, BLUE);
	GrFillEllipse(g, 10, 10, 70, 70);
	CHECK(Pixel(60, 60) == BLUE && Pixel(61, 60) == WHITE &&
	      Pixel(64, 40) == BLUE && Pixel(32, 24) == WHITE);

	/* a custom hatch: horizontal dashes 2 on, 6 off, every 8 */
	memset(&dashed, 0, sizeof(dashed));
	dashed.hp.HP_numLines = 1;
	hl = (HatchLine *) (dashed.raw + sizeof(HatchPattern));
	hl->HL_deltaY.WWF_int = 8;
	hl->HL_color.CQ_info = CF_RGB;
	hl->HL_color.CQ_redOrIndex = 0xff;
	hl->HL_numDashes = 1;
	hd = (HatchDash *) (hl + 1);
	hd->HD_on.WWF_int = 2;
	hd->HD_off.WWF_int = 6;
	gp.HP_type = PT_CUSTOM_HATCH;
	gp.HP_data = 0;
	SetCol(g, WHITE);
	gp.HP_type = PT_SOLID;
	GrSetAreaPattern(g, gp);
	GrFillRect(g, 0, 0, 80, 80);
	gp.HP_type = PT_CUSTOM_HATCH;
	GrSetCustomAreaPattern(g, gp, &dashed,
			       (word) (sizeof(HatchPattern) + sizeof(HatchLine) +
				       sizeof(HatchDash)));
	SetCol(g, BLUE);			/* the line's own red */
	GrFillRect(g, 10, 10, 50, 50);
	CHECK(Pixel(36, 36) == RED && Pixel(38, 36) == RED &&	/* square */
	      Pixel(40, 36) == WHITE && Pixel(44, 36) == RED &&	/* ends */
	      Pixel(36, 37) == WHITE);
	gp = GrGetAreaPattern(g, &cust, &csize);
	CHECK(gp.HP_type == PT_CUSTOM_HATCH && cust && csize ==
	      sizeof(HatchPattern) + sizeof(HatchLine) + sizeof(HatchDash));
	if (cust)
	    MemFree(cust);

	/* a custom bitmap tiled from the origin: 8x8, its top left 4x4
	 * black */
	tile.b.B_width = 8; tile.b.B_height = 8;
	tile.b.B_compact = BMC_UNCOMPACTED; tile.b.B_type = BMF_MONO;
	memset(tile.raw + 6, 0, 8);
	memset(tile.raw + 6, 0xf0, 4);
	gp.HP_type = PT_SOLID;
	GrSetAreaPattern(g, gp);
	SetCol(g, GREEN);
	GrFillRect(g, 0, 0, 80, 80);
	gp.HP_type = PT_CUSTOM_BITMAP;
	GrSetCustomAreaPattern(g, gp, &tile, (word) (6 + 8));
	GrFillRect(g, 10, 10, 50, 50);
	CHECK(Pixel(36, 36) == BLACK && Pixel(40, 36) == WHITE &&
	      Pixel(36, 40) == WHITE && Pixel(44, 44) == BLACK &&
	      Pixel(25, 36) == GREEN && Pixel(72, 36) == GREEN);

	/* a path filled with the pattern */
	GrBeginPath(g, PCT_REPLACE);
	GrFillRect(g, 50, 10, 70, 30);
	GrEndPath(g);
	GrFillPath(g, ODD_EVEN);
	CHECK(Pixel(76, 36) == BLACK && Pixel(80, 36) == WHITE &&
	      Pixel(86, 36) == BLACK && Pixel(76, 40) == WHITE);

	/* from a graphics string: the pattern element stored and played */
	{
	    MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	    word ch = 0;
	    GStateHandle gs, ld;
	    gp.HP_type = PT_SOLID;
	    GrSetAreaPattern(g, gp);
	    SetCol(g, WHITE);
	    GrFillRect(g, 0, 0, 80, 80);
	    gs = GrCreateGString(blk, GST_CHUNK, &ch);
	    gp.HP_type = PT_CUSTOM_HATCH;
	    GrSetCustomAreaPattern(gs, gp, &dashed,
				   (word) (sizeof(HatchPattern) +
					   sizeof(HatchLine) +
					   sizeof(HatchDash)));
	    GrFillRect(gs, 10, 10, 50, 50);
	    GrEndGString(gs);
	    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	    ld = GrLoadGString(blk, GST_CHUNK, ch);
	    CHECK(GrDrawGString(g, ld, 0, 0, 0, NULL) == GSRT_COMPLETE &&
		  Pixel(36, 36) == RED && Pixel(40, 36) == WHITE);
	    GrDestroyGString(ld, g, GSKT_KILL_DATA);
	    MemFree(blk);
	    gp = GrGetAreaPattern(g, NULL, NULL);
	    CHECK(gp.HP_type == PT_CUSTOM_HATCH);
	}

	/* text in a hatch (the text color) */
	gp.HP_type = PT_SOLID;
	GrSetAreaPattern(g, gp);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	gp.HP_type = PT_SYSTEM_HATCH;
	gp.HP_data = SH_HORIZONTAL;
	GrSetTextPattern(g, gp);
	GrSetTextColor(g, CF_RGB, 0, 0, 0xff);
	{
	    word x, y, blue = 0, rows = 0;
	    GrSetFont(g, ttFont, 40UL << 16);
	    GrDrawText(g, 5, 5, "I", 0);
	    for (y = 25; y < 85; y++) {
		word n = 0;
		for (x = 25; x < 55; x++)
		    n += Pixel(x, y) == BLUE;
		blue += n;
		rows += n != 0;
		if (n && (y - 20) % 4)
		    rows = 1000;		/* only the hatch's rows */
	    }
	    CHECK(blue >= 40 && rows >= 8 && rows < 1000);
	    GrSetFont(g, FID_BERKELEY, 10UL << 16);
	}
	gp.HP_type = PT_SOLID;
	GrSetTextPattern(g, gp);
	GrSetTextColor(g, CF_RGB, 0, 0, 0);
	GrSetAreaPattern(g, gp);
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(40, 33) == WHITE);
    }

    /* a bitmap in a path: the rectangle it covers (GR_DRAW_RECT; at
     * the pen GR_DRAW_RECT_TO), not drawn while the path is defined */
    {
	static union { Bitmap b; byte raw[64]; } bm;
	Rectangle pb;

	memset(&bm, 0, sizeof(bm));
	bm.b.B_width = 16; bm.b.B_height = 8;
	bm.b.B_compact = BMC_UNCOMPACTED; bm.b.B_type = BMF_MONO;
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	GrBeginPath(g, PCT_REPLACE);
	GrDrawBitmap(g, 10, 10, &bm.b, NULL);
	GrMoveTo(g, 40, 40);
	GrFillBitmapAtCP(g, &bm.b, NULL);
	GrEndPath(g);
	CHECK(Pixel(35, 35) == WHITE);		/* nothing drawn */
	CHECK(!GrGetPathBounds(g, GPT_CURRENT, &pb) && pb.R_left == 10 &&
	      pb.R_top == 10 && pb.R_right >= 55 && pb.R_right <= 57 &&
	      pb.R_bottom >= 47 && pb.R_bottom <= 49);
	SetCol(g, RED);
	GrFillPath(g, ODD_EVEN);
	CHECK(Pixel(30, 30) == RED && Pixel(45, 37) == RED &&
	      Pixel(65, 65) == RED && Pixel(70, 66) == RED &&
	      Pixel(50, 50) == WHITE && Pixel(30, 40) == WHITE);
	CHECK(GrTestPointInPath(g, 20, 15, ODD_EVEN) &&
	      !GrTestPointInPath(g, 30, 30, ODD_EVEN));
	GrBeginPath(g, PCT_NULL);
	GrEndPath(g);
    }

    /* the bounds of graphics strings (in page coordinates while
     * playing, back through the transformation at the start) */
    {
	MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	static union { Bitmap b; byte raw[16]; } bm;
	GStateHandle gs, sc;
	RectDWord rd;
	Rectangle r;
	word ch[9], i;

	bm.b.B_width = 16; bm.b.B_height = 2;
	bm.b.B_compact = BMC_UNCOMPACTED; bm.b.B_type = BMF_MONO;
	for (i = 0; i < 9; i++) {
	    ch[i] = 0;
	    gs = GrCreateGString(blk, GST_CHUNK, &ch[i]);
	    switch (i) {
	    case 0:			/* a filled rectangle */
		GrFillRect(gs, 10, 20, 30, 40);
		break;
	    case 1:			/* a line: half its width around */
		GrSetLineWidth(gs, 4UL << 16);
		GrDrawLine(gs, 0, 0, 10, 0);
		break;
	    case 2:			/* GR_SET_GSTRING_BOUNDS, the pen */
		GrSetGStringBounds(gs, -5, -5, 50, 50);
		GrMoveTo(gs, 100, 100);
		GrSetLineWidth(gs, 2UL << 16);
		GrDrawLineTo(gs, 110, 100);
		break;
	    case 3:			/* an ellipse, an arc */
		GrFillEllipse(gs, 0, 0, 40, 20);
		GrSetLineWidth(gs, 0);
		GrDrawArc(gs, 100, 0, 140, 40, 0, 90, ACT_OPEN);
		break;
	    case 4:			/* a bitmap */
		GrDrawBitmap(gs, 5, 5, &bm.b, NULL);
		break;
	    case 5:			/* rotated */
		GrApplyRotation(gs, 90UL << 16);
		GrFillRect(gs, 0, 0, 10, 20);
		break;
	    case 6:			/* text in a bitmap font: its box */
		GrDrawText(gs, 0, 30, "Hi", 0);
		break;
	    case 7:			/* text in Cooper Black: its ink */
		GrSetFont(gs, ttFont, 40UL << 16);
		GrDrawChar(gs, 0, 0, 'I');
		break;
	    default:			/* empty */
		break;
	    }
	    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
	    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	}
	GSBounds(blk, ch[0], 0, 0, &rd);
	CHECK(RD_IS(rd, 10, 20, 30, 40));
	GSBounds(blk, ch[1], 0, 0, &rd);
	CHECK(RD_IS(rd, -2, -2, 12, 2));
	GSBounds(blk, ch[2], 0, 0, &rd);
	CHECK(RD_IS(rd, -5, -5, 111, 101));
	GSBounds(blk, ch[2], 0, GSC_OUTPUT, &rd); /* up to the line */
	CHECK(RD_IS(rd, -5, -5, 50, 50));
	GSBounds(blk, ch[3], 0, 0, &rd);	/* arc: 0 to 90 degrees */
	CHECK(rd.RD_left >= -1 && rd.RD_left <= 1 && rd.RD_top >= -1 &&
	      rd.RD_top <= 1 && rd.RD_right >= 139 && rd.RD_right <= 141 &&
	      rd.RD_bottom >= 19 && rd.RD_bottom <= 21);
	GSBounds(blk, ch[4], 0, 0, &rd);
	CHECK(RD_IS(rd, 5, 5, 21, 7));
	GSBounds(blk, ch[5], 0, 0, &rd);
	CHECK(rd.RD_right - rd.RD_left == 20 && rd.RD_bottom - rd.RD_top == 10);
	GSBounds(blk, ch[6], 0, 0, &rd);
	sc = GrCreateState(0);
	CHECK(rd.RD_left == 0 &&
	      rd.RD_right == (sdword) GrTextWidth(sc, "Hi", 0) &&
	      rd.RD_bottom - rd.RD_top ==
		  (sdword) GrFontMetrics(sc, GFMI_HEIGHT_ROUNDED));
	GSBounds(blk, ch[7], 0, 0, &rd);
	CHECK(rd.RD_left >= 0 && rd.RD_right - rd.RD_left > 8 &&
	      rd.RD_right - rd.RD_left < 30 && rd.RD_bottom - rd.RD_top > 20 &&
	      rd.RD_bottom - rd.RD_top < 45);
	GSBounds(blk, ch[8], 0, 0, &rd);
	CHECK(RD_IS(rd, 0, 0, 0, 0));
	/* through a scale of the GState passed: its document coordinates */
	GrApplyScale(sc, 2UL << 16, 3UL << 16);
	GSBounds(blk, ch[0], sc, 0, &rd);
	CHECK(RD_IS(rd, 10, 20, 30, 40));
	gs = GrLoadGString(blk, GST_CHUNK, ch[4]);
	CHECK(!GrGetGStringBounds(gs, sc, 0, &r) && r.R_left == 5 &&
	      r.R_top == 5 && r.R_right == 21 && r.R_bottom == 7);
	GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
	GrDestroyState(sc);
	MemFree(blk);
    }

    /* a masked window (WCF_MASKED, how the specific UI darkens a
     * disabled one): drawn through a 50% checker aligned to the window
     * (A at 20,20: where x + y is even); washing it out draws the other
     * half black */
    {
	optr col = (optr) (0xff | ((dword) (WCF_RGB | WCF_PLAIN | WCF_MASKED)
				   << 8) | (0xffUL << 16) | (0xffUL << 24));
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	WinSetInfo(a, WIT_COLOR, col);
	SetCol(g, RED);
	GrFillRect(g, 10, 10, 50, 50);
	CHECK(Pixel(40, 40) == RED && Pixel(41, 41) == RED &&
	      Pixel(41, 40) == WHITE && Pixel(40, 41) == WHITE);
	GrInvalRect(g, 10, 10, 50, 50);	/* washed: white, mask black */
	CHECK(Pixel(40, 40) == WHITE && Pixel(41, 40) == BLACK &&
	      Pixel(40, 41) == BLACK && Pixel(41, 41) == WHITE);
	WinSetInfo(a, WIT_COLOR, (optr) (0xff | ((dword) (WCF_RGB | WCF_PLAIN)
						  << 8) | (0xffUL << 16) |
					 (0xffUL << 24)));
	SetCol(g, WHITE);
	GrFillRect(g, 0, 0, 80, 80);
	CHECK(Pixel(41, 40) == WHITE && Pixel(40, 40) == WHITE);
    }

    /* save under areas: a window opened with WPF_SAVE_UNDER over A
     * (screen 40..70, 30..60); closing it puts A's pixels back without
     * washing A out, unless A was drawn to or invalidated under it, or
     * the area was given up (a window closed within the screen) */
    {
	WindowHandle su, top;
	Window *sw;
	int i;

	for (i = 0; i < 5; i++) {
	    SetCol(g, RED);
	    GrFillRect(g, 0, 0, 80, 80);
	    su = Open(root, WPF_SAVE_UNDER, GREEN, 40, 30, 70, 60);
	    sw = MemLock(su);
	    CHECK(sw->W_saveUnder != 0);
	    MemUnlock(su);
	    CHECK(Pixel(50, 40) == GREEN && Pixel(30, 40) == RED);
	    if (i == 1) {		/* drawn to under it: clipped */
		SetCol(g, BLUE);
		GrFillRect(g, 25, 15, 35, 25);
		CHECK(Pixel(50, 40) == GREEN && Pixel(45, 35) == GREEN);
	    } else if (i == 2) {	/* drawn to beside it */
		SetCol(g, BLUE);
		GrFillRect(g, 0, 0, 5, 5);
	    } else if (i == 3)		/* invalidated under it */
		GrInvalRect(g, 25, 15, 35, 25);
	    else if (i == 4) {		/* a window over it stays (a */
		top = Open(root, 0, BLUE, 60, 50, 90, 80); /* sibling) */
		sw = MemLock(su);
		CHECK(sw->W_saveUnder != 0);
		MemUnlock(su);
		WinClose(top);		/* its close gives it up */
		sw = MemLock(su);
		CHECK(sw->W_saveUnder == 0);
		MemUnlock(su);
		CHECK(Pixel(65, 55) == GREEN);
	    }
	    WinClose(su);
	    if (i == 0 || i == 2)
		CHECK(Pixel(50, 40) == RED && Pixel(70, 60) == RED &&
		      Pixel(30, 40) == RED);
	    else
		CHECK(Pixel(50, 40) == WHITE && Pixel(30, 40) == RED);
	}
	/* many: the ninth asks for the oldest's bit */
	{
	    WindowHandle many[9];
	    for (i = 0; i < 9; i++)
		many[i] = Open(root, WPF_SAVE_UNDER, GREEN, (sword) (200 + i),
			       150, (sword) (210 + i), 160);
	    sw = MemLock(many[0]);
	    CHECK(sw->W_saveUnder == 0);
	    MemUnlock(many[0]);
	    for (i = 8; i >= 0; i--)
		WinClose(many[i]);
	    CHECK(Pixel(205, 155) == GREY);
	}
    }

    /* an update: only the invalid area is drawn */
    SetCol(g, BLUE);
    GrFillRect(g, 0, 0, 100, 100);
    WinInvalReg(a, NULL, 0, 0, 9, 9);	/* plain: washed white, valid */
    CHECK(Pixel(20, 20) == WHITE && Pixel(29, 29) == WHITE &&
	  Pixel(30, 30) == BLUE);
    WinSetInfo(a, WIT_COLOR, (optr) (WCF_RGB << 8) | 0xff |
	       (0xffUL << 16) | (0xffUL << 24));
    {
	Window *w = MemLock(a);
	w->W_color &= (WinColorFlags) ~WCF_PLAIN;	/* exposures now */
	MemUnlock(a);
    }
    WinInvalReg(a, NULL, 0, 0, 9, 9);
    GrBeginUpdate(g);
    SetCol(g, GREEN);
    GrFillRect(g, 0, 0, 50, 50);
    GrEndUpdate(g);
    CHECK(Pixel(20, 20) == GREEN && Pixel(29, 29) == GREEN &&
	  Pixel(30, 30) == BLUE && Pixel(40, 40) != GREEN);

    /* B moved away: A gets back what B covered, washed white; the root
     * where B was, grey */
    WinMove(b, 100, 0, 0);
    CHECK(Pixel(110, 70) == WHITE && Pixel(150, 120) == GREY &&
	  Pixel(210, 70) == BLUE);

    GrDestroyState(g);
    WinClose(b);
    WinClose(a);
    CHECK(Pixel(50, 50) == GREY && Pixel(210, 70) == GREY);
    WinClose(root);

    printf("%s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
