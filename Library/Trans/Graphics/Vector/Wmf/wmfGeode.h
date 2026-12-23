/*
 * wmfGeode.h -- after wmfGeode.def, wmf.def, wmfConstant.def and
 * wmfMacro.def: what the files of the Windows metafile library (wmf.geo)
 * share.
 */
#ifndef __WMFGEODE_H
#define __WMFGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <resource.h>
#include <ec.h>
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <hugearr.h>
#include <graphics.h>
#include <gstring.h>
#include <color.h>
#include <fontID.h>
#include <geoworks.h>
#include <xlatLib.h>

/* wmf.def */
#define SIZE_OF_WMF_HEADER	18	/* WMFFileHeader */
#define SIZE_ALDUS_HDR		22	/* the Aldus placeable header */
#define SIZE_ALDUS_KEY		4
#define ALDUS_HDR_KEY1		0xcdd7	/* the key is 0x9ac6cdd7 */
#define ALDUS_HDR_KEY2		0x9ac6
#define SIZE_MAX_FIXED_PARMS	0x10	/* MetafileInfo.MI_paramBuffer */
#define DEFAULT_POINT_SIZE	12
#define VECTOR_EOF		(-1)	/* the handler of the EOF record */
#define INVALID_WMF_OPCODE	(-1)

/* the background modes */
#define OPAQUE			2
#define TRANSPARENT		1

/* brush styles */
#define BS_SOLID		0
#define BS_HOLLOW		1
#define BS_HATCHED		2
#define BS_PATTERN		3
#define BS_DIBPATTERN		5

/* hatch styles */
#define HS_HORIZONTAL		0
#define HS_VERTICAL		1
#define HS_FDIAGONAL		2
#define HS_BDIAGONAL		3
#define HS_CROSS		4
#define HS_DIAGCROSS		5

/* pen styles */
#define PS_SOLID		0
#define PS_DASH			1
#define PS_DOT			2
#define PS_DASHDOT		3
#define PS_DASHDOTDOT		4
#define PS_NULL			5
#define PS_INSIDEFRAME		6

/* the Escape of a comment */
#define MFCOMMENT		0x000f

/* a record of a metafile: the size in words (with these 3), the function */
#define SIZE_OF_RECORD_HEADER	6
#define WORDS_OF_RECORD_HEADER	3

/*
 * What the drawing objects of the metafile (pens and brushes) are.  The
 * asm kept in a huge array of the transfer VM file the address of a
 * routine of its own and the parameters of the routine (MetaRoutine and
 * MetaBrushObj, MetaPatternObj, MetaPenObj); here the object list is in
 * memory and the kind says what selecting the object does.  A free slot
 * (the asm: a null segment of the routine) has the kind WOK_FREE.
 */
typedef enum {
    WOK_FREE = 0,
    WOK_SOLID_BRUSH,		/* WmfSetBrushSolid: area pattern and attrs */
    WOK_HATCH_BRUSH,		/* WmfSetBrushPattern: a hatch */
    WOK_PEN			/* GrSetLineAttr */
} WmfObjectKind;

typedef struct {
    WmfObjectKind	WO_kind;
    AreaAttr		WO_area;	/* WOK_SOLID_BRUSH */
    GraphicPattern	WO_pattern;	/* WOK_HATCH_BRUSH */
    LineAttr		WO_line;	/* WOK_PEN */
} WmfObject;

/* MetafileInfo, and what goes with it: the stack frame of ImportWMF */
typedef struct {
    FileHandle		MI_wmf;		/* the metafile */
    VMFileHandle	MI_outfile;	/* the transfer VM file */
    GStateHandle	MI_gstring;	/* the graphics string made */
    word		MI_bkMode;	/* OPAQUE or TRANSPARENT */
    byte		MI_bkColor[4];	/* red, green, blue, 0: a COLORREF */
    word		MI_pointSize;
    byte		MI_polyFillMode;
    WmfObject		*MI_objects;	/* the object list (huge array) */
    word		MI_nStored;	/* its elements */
    word		MI_capacity;
    word		MI_freeObjs;	/* objects deleted since */
    word		MI_currObjs;	/* objects created less deleted */
    word		MI_numObjects;	/* the most there are at one time */
    dword		MI_left;	/* bytes of the record not read yet */
    Boolean		MI_eof;		/* the EOF record was read */
    byte		MI_paramBuffer[SIZE_MAX_FIXED_PARMS];
} MetafileInfo;

TransError ImportWMF(FileHandle wmf, VMFileHandle vmFile, VMChain *chain);

#endif /* __WMFGEODE_H */
