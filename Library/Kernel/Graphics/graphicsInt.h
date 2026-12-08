/*
 * graphicsInt.h -- inside the graphics system of the C kernel (after
 * graphicsConstant.def, graphicsVariable.def and graphicsMacro.def).
 */
#ifndef __GRAPHICSINT_H
#define __GRAPHICSINT_H

#include "kernelC.h"
#include <graphics.h>
#include <gstring.h>
#include <color.h>
#include <lmem.h>
#include <Internal/gstate.h>
#include <Internal/window.h>
#include <stddef.h>
#include <string.h>
#include <stdint.h>
#include <geosdriver.h>
#include <Internal/videoDr.h>
#include <Internal/tmatrix.h>
#include <Internal/fontDr.h>

/* graphicsTables.c */
#define GR_NUM_SYS_DRAW_MASKS	90
extern const DrawMask grSysDrawMasks[GR_NUM_SYS_DRAW_MASKS];
extern const byte grDefaultPalette[256 * 3];
extern const byte grSysDashArrays[4][1 + 2 * 3];
extern const word grSinIntTable[91];
extern const word grSinFracTable[90];

/* TextMode bits only the kernel sets (TM_INTERNAL) */
#define GR_TM_INTERNAL		0x70
/* the styles the kernel draws itself, not the font (KERNEL_STYLES) */
#define GR_KERNEL_STYLES	(TS_UNDERLINE | TS_STRIKE_THRU)

/* graphicsMath.c: the asm's internal names */
#define GR_WWF(i, f)	((WWFixedAsDWord) (((dword) (word) (i) << 16) | (word) (f)))
WWFixedAsDWord GrReciprocal32(WWFixedAsDWord v);
/* GrSDiv32 and GrUDiv32: FALSE on overflow (*q undefined) */
Boolean GrSDiv32(WWFixedAsDWord dividend, WWFixedAsDWord divisor,
		 WWFixedAsDWord *q);
Boolean GrUDiv32(WWFixedAsDWord dividend, WWFixedAsDWord divisor,
		 WWFixedAsDWord *q);

/* graphicsTransformUtils.c: values in 1/65536 as int64_t */
int64_t GrDWF(const DWFixed *d);
void GrSetDWF(DWFixed *d, int64_t v);
int64_t GrMulWD(sdword w, int64_t d);
void GrMatSetFlags(TMatrix *m);
void GrMatIdentity(TMatrix *m);
void GrMatMul(TMatrix *r, const TMatrix *a, const TMatrix *b);
void GrMatScale(TMatrix *m, WWFixedAsDWord sx, WWFixedAsDWord sy);
void GrMatRotate(TMatrix *m, WWFixedAsDWord angle);
void GrMatTranslate(TMatrix *m, int64_t tx, int64_t ty);
void GrMatFromTransMatrix(TMatrix *m, const TransMatrix *tm);
void GrMatToTransMatrix(const TMatrix *m, TransMatrix *tm);
void GrMatTransDWF(const TMatrix *m, int64_t *x, int64_t *y);
void GrMatCalcInverse(TMatrix *m);
void GrMatUntransDWF(TMatrix *m, int64_t *x, int64_t *y);
Boolean GrRoundToWord(int64_t v, sword *r);

/* graphicsTransform.c: the matrix from document to device coordinates
 * of a GState (the window's W_curTMatrix, composed when not valid, or
 * the GState's own); unlock with GrUnlockTransform */
TMatrix *GrLockTransform(GStateHandle gstate, GState **gs, Window **win);
void GrUnlockTransform(GStateHandle gstate, GState *gs, Window *win);
void GrComposeMatrix(GStateHandle gstate, GState *gs, Window *w);

/* graphicsUtils.c: drawing (EnterGraphics, ExitGraphics) */
typedef struct {
    GStateHandle	GD_gstate;
    GState		*GD_gs;
    WindowHandle	GD_win;		/* 0: nothing to draw on */
    Window		*GD_w;
} GrDraw;
void GrEnterGraphics(GStateHandle gstate, GrDraw *d);
void GrExitGraphics(GrDraw *d);
Boolean GrTrivialReject(const GrDraw *d);	/* TRUE: nothing to draw */
Boolean GrTransDev(const GrDraw *d, sword x, sword y, sword *dx,
		   sword *dy);			/* FALSE: overflow */
Boolean GrGetDevPenPos(const GrDraw *d, sword *x, sword *y);
void GrSetDocPenPos(GState *gs, sword x, sword y);
void GrSetDocWWFPenPos(GState *gs, sdword x, sdword y);
Boolean GrCallDriver(const GrDraw *d, word function, DriverRegs *r,
		     word attr);

/* graphicsOutput.c, graphicsLine.c */
void GrFillRectLow(const GrDraw *d, sword l, sword t, sword r, sword b,
		   word attr);
void GrDrawLineLow(const GrDraw *d, sword x1, sword y1, sword x2, sword y2,
		   word attr);
Boolean GrRejectRect(const GrDraw *d, sword l, sword t, sword r, sword b);
void GrAdjustLineEnds(const GState *gs, sword *x1, sword *y1, sword *x2,
		      sword *y2);

/* graphicsPolyline.c: points in the separator format (C heap) */
sword *GrSeparatorFormat(const GrDraw *d, const Point *points, word n,
			 Boolean close, word *count);
void GrPolylineBounds(const sword *sep, Rectangle *b);
word GrScaleScalar(const GrDraw *d, sdword len);
void GrScaleLineWidth(const GrDraw *d);
Boolean GrCheckThinLine(const GrDraw *d);
void GrDrawSeparatorFormat(const GrDraw *d, const sword *sep, word brush);
void GrDrawPolylineLow(const GrDraw *d, const sword *sep, word count,
		       Boolean connected);
void GrDrawPolylineMed(const GrDraw *d, const sword *sep, word count,
		       Boolean connected);
void GrDrawPolylineDoc(const GrDraw *d, const Point *points, word n,
		       Boolean connected);

/* graphicsPolygon.c */
word *GrPolygonRegion(const Window *w, const sword *sep, word n,
		      RegionFillRule rule, Boolean trivial);
void GrDrawPolygonDev(const GrDraw *d, const sword *sep, word n,
		      RegionFillRule rule, word attr);

/* graphicsMath.c, not in graphics.h */
WWFixedAsDWord GrSqrWWFixed(WWFixedAsDWord i);

/* graphicsCalcConic.c: the conic section scan converter (ConicParams) */
#define GR_CT_ELLIPSE		0
#define GR_CT_ARC		1
#define GR_CAI_FIND_START	0
#define GR_CAI_FIND_END		1
#define GR_CAI_DONE		2
typedef struct {
    Point	C_center;	/* doubled device coordinates, as are all */
    Point	C_beg;		/* where the algorithm starts */
    Point	C_end;		/* and ends */
    int64_t	C_A, C_B, C_C, C_D, C_E, C_F;	/* Ax^2+Bxy+Cy^2+Dx+Ey+F */
    sword	C_winTop;	/* device: points outside these rows */
    sword	C_winBot;	/*   are left out */
    Rectangle	C_bounds;	/* the even octants stop outside */
    byte	C_conicType;	/* GR_CT_ */
    byte	C_conicInfo;	/* GR_CAI_ */
    Point	C_conicBeg;	/* an arc's ends, device */
    Point	C_conicEnd;
} GrConic;
sword *GrCalcConic(GrConic *c, word *count);

/* graphicsCalcEllipse.c: CalcEllipseFlags */
#define GR_CET_ELLIPSE		0
#define GR_CET_BOUNDED_ARC	2
#define GR_CET_BOUNDED_ARC_RR	4
#define GR_CET_3PT_ARC		6
#define GR_CEF_TYPE		0x0007
#define GR_CEF_COLINEAR		0x4000
#define GR_CEF_DONT_TRANSFORM	0x8000
/* the arc parameters CalcEllipse takes and returns (the asm's
 * BoundedArcParams, ThreePointArcParams and ArcReturnParams over one
 * stack buffer, and the close type after it) */
typedef struct {
    word	GA_close;	/* ArcCloseType */
    Point	GA_startPoint;	/* bounded arcs: device */
    Point	GA_endPoint;
    PointWWFixed GA_point1;	/* 3-point arcs: document, point2 the */
    PointWWFixed GA_point2;	/*   center once converted to bounds */
    PointWWFixed GA_point3;
    Point	GA_start;	/* returned: the arc's ends and center, */
    Point	GA_end;		/*   device */
    Point	GA_center;
} GrArcParams;
Boolean GrTestFlip(const GrDraw *d);
sword *GrCalcEllipse(const GrDraw *d, sword l, sword t, sword r, sword b,
		     word flags, GrArcParams *ap, word *count, sword *top,
		     sword *bot);

/* graphicsRaster.c: CalcLineSize */
word GrBitmapLineSize(word width, byte type);
/* graphicsRasterDraw.c: UncompactPackBits, n bytes from *src (moved on)
 * to dst */
void GrUnpackBits(const byte **src, byte *dst, dword n);
/* BltCommon: in window wh (locked, the tree too), screen coordinates */
void GrBltCommon(WindowHandle wh, sword sx, sword sy, sword dx, sword dy,
		 word width, word height, BLTMode mode);

/* graphicsArcLow.c */
void GrFillEllipseDev(const GrDraw *d, sword l, sword t, sword r, sword b,
		      word attr);
void GrDrawArcEllipseLow(const GrDraw *d, sword l, sword t, sword r,
			 sword b, word flags, GrArcParams *ap);
void GrFillArcEllipseLow(const GrDraw *d, sword l, sword t, sword r,
			 sword b, word flags, GrArcParams *ap, word attr);
void GrSetupArcLow(const GrDraw *d, sword l, sword t, sword r, sword b,
		   sword angle1, sword angle2, GrArcParams *ap);
word GrSetupArc3PointLow(const GrDraw *d, GrArcParams *ap, sword *l,
			 sword *t, sword *r, sword *b);
void GrArcAnglePos(sword l, sword t, sword r, sword b, sword angle,
		   sword *x, sword *y);

/* graphicsFatLine.c */
void GrDrawFatLines(const GrDraw *d, const sword *sep, Boolean connected);

/* graphicsLineStyles.c */
sword *GrDashPolyline(const GrDraw *d, const sword *sep, word count);
void GrDrawLineLowStyled(const GrDraw *d, sword x1, sword y1, sword x2,
			 sword y2, word attr);

/* graphicsColor.c */
byte GrMapRGBtoIndex(const byte *palette, word last, byte red, byte green,
		     byte blue);
/* the palette for a GState: the window's, or the default; *win is the
 * window to unlock after (GrUnlockPalette) */
const byte *GrLockPalette(const GState *gs, word *last, Handle *win);
void GrUnlockPalette(Handle win);
/* SetColor: index and RGB of a color into ca */
void GrSetColorIn(const GState *gs, CommonAttr *ca, ColorFlag flag,
		  byte redOrIndex, byte green, byte blue);

/* graphicsState.c */
void GrSetMaskIn(GState *gs, CommonAttr *ca, SysDrawMask sdm,
		 const DrawMask *custom);
void GrShiftMask(GState *gs, DrawMask m, byte xShift, byte yShift);
void GrUpdateOpts(GState *gs);
/* IntExitGState: the window's cached flags for this GState, and'ed */
void GrWinStateFlags(GStateHandle gstate, const GState *gs, WinGrFlags keep,
		     WinGrRegFlags keepReg);

/* graphicsVariable.c: the fonts (set at the start, graphicsInit.c) */
extern MemHandle fontBlkHandle;		/* the font info block, or 0 */
extern FontID defaultFontID;
extern word defaultFontSize;
extern Handle defaultFontHandle;	/* the default font's FontBuf */
extern TMatrix grIdentityMatrix;
void GrDefaultFontAttrs(FontCommonAttrs *fa);

/* graphicsChars.c: the font manager; the info block locked around the
 * calls that take its chunks */
void *GrFontChunk(ChunkHandle ch, word *size);
FontsAvailEntry *GrFontAvailEntry(FontID id);
FontInfo *GrFontAvailable(FontID *id);	/* or one of another maker */
PointSizeEntry *GrPointSizeTab(FontInfo *fi, word *n);
OutlineDataEntry *GrOutlineTab(FontInfo *fi, word *n);
Boolean GrNearestBitmap(FontInfo *fi, sdword size, TextStyle style,
			Boolean absolute, sdword *found, TextStyle *foundStyle);
Boolean GrNearestOutline(FontInfo *fi, TextStyle style,
			 TextStyle *foundStyle);
word GrAddInUseEntry(const FontCommonAttrs *attrs, TextStyle style,
		     const TMatrix *m);
FileHandle GrEnsureFontFileOpen(FontID id);
Boolean GrConvertBitmapFont(const byte *img, word size, MemHandle mh);
Boolean GrLoadBitmapFont(FileHandle fh, const PointSizeEntry *pse,
			 MemHandle mh);
Boolean GrCallFontDriverID(FontMaker maker, word function, DriverRegs *r);
Boolean GrCallFontDriver(GStateHandle gstate, word function, DriverRegs *r);
void GrInvalidateFont(GState *gs);
FontBuf *GrLockFont(GState *gs, const TMatrix *m);	/* NULL: no font */
void GrUnlockFont(GState *gs);
void GrRecalcKernValues(GState *gs);

/* graphicsFont.c, graphicsTextMetrics.c: widths in 1/256 */
CharTableEntry *GrCharEntry(const FontBuf *fb, word ch);
sdword GrPairKern(const FontBuf *fb, byte prev, byte ch);
sdword GrCharAdvance(const GState *gs, const FontBuf *fb, byte ch,
		     byte prev, CharTableFlags *prevFlags);
sdword GrTextWidthLow(const GState *gs, const FontBuf *fb, const char *str,
		      word size);


/* graphicsString*.c: a graphics string (GString of graphicsConstant.def,
 * in the host layout).  The elements are bytes in the DOS16 layout
 * (gstring.def) wherever they are kept. */
#define GSF_HANDLE_TYPE		0x0007	/* GStringType */
#define GSF_ELEMENT_READY	0x0008	/* read, not played */
#define GSF_ERROR		0x0010	/* a write failed */
#define GSF_XFORM_SAVED		0x0020
#define GSF_CONTINUING		0x0040	/* a partial play goes on */
#define GSF_COMPACT_BITMAPS	0x0100
#define GSF_FIGURE_BOUNDS	0x0200

typedef struct {
    word	GSS_flags;
    Handle	GSS_hString;	/* block, file or VM file */
    word	GSS_firstBlock;	/* chunk or VM block */
    dword	GSS_curPos;	/* chunk, ptr, stream: bytes; VM: elements */
    dword	GSS_filePos;	/* stream: its start */
    const byte	*GSS_ptr;	/* GST_PTR */
    byte	*GSS_elem;	/* the element read (C heap) */
    word	GSS_elemCap;
    word	GSS_lastSize;
    byte	*GSS_buf;	/* GST_PATH: the elements (C heap) */
    word	GSS_bufLen;
} GStringBlock;

/* the element table (gstring.def): fixed size, and for a variable one
 * the offset of its count and what it counts */
#define GSV_BYTES	1
#define GSV_WORDS	2
#define GSV_COORDS	3
#define GSV_RGB		4	/* RGB values: three bytes a count */
typedef struct {
    byte	GSEI_size;
    byte	GSEI_var;
    byte	GSEI_varOff;
} GSElemInfo;
#define GS_NUM_ELEMENTS	0xb0
#define GSE_INVALID	0xff
extern const GSElemInfo grGSElemInfo[GS_NUM_ELEMENTS];
/* the size of the element at e (avail bytes there); 0 if not valid */
word GrGSElemSize(const byte *e, dword avail);

/* GSStore: the element (data, size bytes) into the graphics string of
 * a GState; TRUE if it has one.  The format of GrGSRecord: b byte, w
 * word, d dword, f WBFixed (from a WWFixedAsDWord), D DWFixed (a
 * pointer), r bytes (a pointer and a word count). */
Boolean GrGSStore(Handle gstring, const void *data, word size);
Boolean GrGSRecord(GStateHandle gstate, byte opcode, const char *fmt, ...);
Handle GrGStringOf(GStateHandle gstate);	/* 0: not a graphics string */
#define GR_WWF_D(w)	(((dword) (word) (w).WWF_int << 16) | (word) (w).WWF_frac)
#define GR_WBF_D(w)	(((dword) (word) (w).WBF_int << 16) | \
			 ((dword) (byte) (w).WBF_frac << 8))
word GrBitmapStringSize(const Bitmap *bm);	/* graphicsBitmapString.c */
sword *GrSplineDevPoints(const GrDraw *d, const Point *points, word n,
			 word *count);
sword *GrRoundRectDevPoints(const GrDraw *d, sword l, sword t, sword r,
			   sword b, word radius, word *count);
byte *GrTextOutline(GStateHandle gstate, int64_t x, int64_t y,
		    const char *str, word size, word *len);
Boolean GrTextBox(GStateHandle gstate, int64_t x, int64_t y, const char *str,
		  word size, int64_t *box);
Boolean GrElementBounds(GrDraw *d, const byte *e, word size, Rectangle *r);
GSRetType GrPlayBounds(GStateHandle gstate, GStateHandle gstring,
		       GSControl flags,
		       void (*bound)(void *ctx, const byte *e, word size),
		       void *ctx);
/* graphicsPattern.c */
Boolean GrPatternStart(GStateHandle gstate, Boolean text);
void GrPatternFinish(GStateHandle gstate, RegionFillRule rule, Boolean text);
Boolean GrPatternFillPath(GStateHandle gstate, RegionFillRule rule);
Boolean GrCloseArc(sword **pts, word *count, const GrArcParams *ap);
void GrPlayElement(GStateHandle gstate, const byte *e);
MemHandle GrAllocPathString(void);
byte *GrFreePathString(MemHandle mh, word *size);
void GrRelMovePen(GStateHandle gstate, WWFixedAsDWord x, WWFixedAsDWord y);

/* graphicsState.c: TextAttr in graphics strings (DOS16 layout) */
#define GR_TEXT_ATTR_SIZE	24
void GrTextAttrEncode(const TextAttr *ta, byte *a);
void GrTextAttrDecode(const byte *a, TextAttr *ta);
void GrSetTextAttrLow(GStateHandle gstate, const TextAttr *ta);

/* graphicsText.c: GR_DRAW_TEXT_FIELD: the opcode and GDF_saved, then
 * per run the count, a TextAttr and the characters */
#define GR_FIELD_HEAD	15
#define GR_FIELD_RUN	(2 + GR_TEXT_ATTR_SIZE)
void GrFieldEncode(const GDF_saved *f, byte *e);
void GrFieldDecode(const byte *e, GDF_saved *f);
int64_t GrWBF64(const WBFixed *w);

typedef struct {
    Point	p1, p2, p3, p4;		/* the box's corners, doubled */
    Point	J;			/* center */
    Point	P, Q;			/* conjugate radii */
    sdword	centerX, centerY;	/* EF_center, WWFixed, not doubled */
    GrConic	conic;
} Frame;

typedef struct {
    GrDraw		*d;
    const Bitmap	*bm;		/* BF_origBM */
    Bitmap *(*cb)(Bitmap *bm);	/* BF_cbFunc */
    Boolean		fill;		/* BMOT_FILL_MASK */
    byte		devType;	/* BF_deviceType */
    sword		x, y;		/* BF_drawPoint */
    sword		errX, errY;	/* BF_drawPointErrorX/Y */
    PutBitsArgs		args;		/* BF_args */
    byte		pal[256 * 3];
    VMFileHandle	hfile;		/* a huge bitmap: its array */
    VMBlockHandle	hblock;
    const byte		*hdata;		/* the locked slice */
    word		hfirst, hn;	/* its scan lines */
    /* format conversion (BMOT_FORMAT) */
    Boolean		conv;
    byte		srcType;	/* BF_origBMtype, simple */
    byte		convTab[256];	/* BF_formatPtr: index to SDM or
					 * index */
    const byte		*cur;		/* the window's palette (RGB to
					 * index) */
    Handle		curWin;
    word		curLast;
    word		fscan;		/* BF_formatScan */
    byte		*cbuf;
    dword		csize;
    /* GrDrawImage */
    ImageFlags		image;		/* BF_imageFlags; 0: a bitmap */
    word		bump;		/* BF_ybump: a pixel's size */
    const byte		*imgPal;	/* the bitmap's palette (RGB) */
    word		imgPalN;
} BMFrame;

/* the source scan lines one after another, through the slices and
 * unpacked (GetSliceComplex) */
typedef struct {
    BMFrame		*f;
    const Bitmap	*bm;		/* the slice */
    const byte		*data;		/* its first scan line */
    word		first, n;	/* its scan lines */
    word		line;		/* BF_origBMscanSize */
    byte		*buf;		/* unpacked */
    dword		size;
} BMSource;

typedef struct {
    sword	*SP_pts;	/* device x, y pairs */
    word	SP_count;
    word	SP_size;
} SplinePoly;

/* graphicsInit.c */
void GrInitFontDriver(GeodeHandle gh);

/* graphicsBitmapCreate.c and graphicsRasterUtils.c */
WWFixedAsDWord GrRatio(word a, word b);
void *GrLockBitmap(GStateHandle gstate, VMFileHandle *file,
	VMBlockHandle *block);

/* graphicsCalcEllipse.c and graphicsOutput.c */
Boolean GrRotated(const GrDraw *d);
Boolean GrOutputTrivialReject(const GrDraw *d, Frame *f, Rectangle *r);

/* graphicsChars.c and graphicsTextObscure.c */
void GrRecalcKern(GState *gs);

/* graphicsLine.c and graphicsOutput.c */
void GrLineToLow(GStateHandle gstate, sword x, sword y);

/* graphicsLineStyles.c and graphicsLine.c */
const byte *GrDashPairs(const GState *gs);
void GrScaleDashLengths(const GrDraw *d, const DashInfo *di,
	WWFixed *patt);

/* graphicsMath.c and graphicsMathObscure.c */
uint32_t GrAbs32(sdword v);

/* graphicsPath.c and graphicsRegion.c */
void GrFreePath(GStateHandle gstate, GetPathType ptype);
void GrPathSetClip(GStateHandle gstate, GetPathType ptype,
	PathCombineType params, RegionFillRule rule);

/* for graphicsBitmapHuge.c: graphicsBitmapString.c (BitmapToPath),
 * graphicsRaster.c, graphicsRasterDraw.c */
Boolean GrPathRect(GStateHandle gstate, Boolean atCP, sword x, sword y,
	XYValueAsDWord size);
void GrBitmapDraw(BMFrame *f, sword x, sword y);
void GrBitmapDoneConvert(BMFrame *f);

/* graphicsSpline.c and graphicsCalcConic.c */
Boolean GrSplineAddPoint(SplinePoly *p, sdword x, sdword y);

/* graphicsStringStore.c and graphicsString.c */
GStateHandle GrAllocGString(Handle han, GStringType type, word *block,
	word flags);

/* graphicsTransform.c and graphicsTransformUtils.c */
void GrExitTrans(GStateHandle gstate, GState *gs);

/* graphicsTransformUtils.c and graphicsMathObscure.c */
int64_t GrMulDDF(int64_t n, int64_t inv);

/* graphicsUtils.c and graphicsState.c */
void GrSetPen(GState *gs, int64_t x, int64_t y);

/* graphicsFont.c and graphicsFontC.c */
Boolean GrCheckFontType(const FontInfo *fi, FontEnumFlags flags,
	word family);
void GrEnumAddFont(FontEnumStruct *e, const FontInfo *fi,
	FontEnumFlags flags);

/* graphicsPattern.c and graphicsC.c */
word GrHatchSize(const HatchPattern *hp);
void GrSetPatternLow(GStateHandle gstate, Boolean text, GraphicPattern pat,
	const void *data, word size);

/* graphicsTextMetrics.c and graphicsC.c */
sdword GrTextWidthStr(GStateHandle gstate, const char *str, word size);

/* the bitmap code, in the files of its asm files */
/* graphicsBitmapString.c */
Boolean BitmapToString(GStateHandle gstate, byte op, Boolean atCP,
	sword x, sword y, const Bitmap *bm,
	Bitmap *(*callback)(Bitmap *bm));
/* a huge bitmap the same way, a slice for each block of the huge array */
Boolean HugeBitmapToString(GStateHandle gstate, byte op, Boolean atCP,
	sword x, sword y, VMFileHandle file, VMBlockHandle block);
/* graphicsImage.c */
void ImageHugeSection(BMFrame *f, sword sy);
/* graphicsRaster.c */
const CBitmap *GrBMComplex(const Bitmap *bm);
/* graphicsRasterDraw.c */
const byte *GrBMSliceData(const BMFrame *f, const Bitmap *bm, word *n);
void GrBMPutBits(BMFrame *f, sword y);
const Bitmap *GrBMNextSlice(BMFrame *f, const Bitmap *bm);
void GrBMUnpack(byte compact, const byte **src, byte *dst, dword n);
void GrBMCallConverted(BMFrame *f, word function, DriverRegs *r,
	word lines);
Boolean GrBMHugeSlice(BMFrame *f, word first);
void InitFormatConversion(BMFrame *f, const Bitmap *bm);
void GrBMDrawUnpacked(BMFrame *f);
/* graphicsRasterRotate.c */
void RotateBitmap(BMFrame *f, sword x, sword y);
/* graphicsRasterScale.c */
Boolean GrBMSourceSlice(BMSource *s, const Bitmap *bm);
const byte *GrBMSourceScan(BMSource *s, word k);
word *GrBMXSteps(const Bitmap *bm, word fw, dword xstep);
void ScaleOneScan(const Bitmap *bm, const byte *s, byte *d,
	const word *xs, word fw, Boolean mirror);
void ScaleSlice(BMFrame *f);
Boolean BMComplexReject(BMFrame *f, sword x, sword y);

/* graphicsRegionRaster.c: a curve halved into the polyline (graphicsSpline.c) */
Boolean RasterBezier(SplinePoly *poly, const sdword *p, int depth);

#endif
