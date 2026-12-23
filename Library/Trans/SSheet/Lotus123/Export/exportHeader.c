/*
 * exportHeader.c -- after exportHeader.asm: the header of the Lotus
 * file that an export writes.  The header is nearly always the same, so
 * the asm keeps it as a template (LotusFileHeader, the records of 1-2-3
 * 2.0 from the BOF to the GRAPH record: 1390 bytes) and the export
 * modifies the range of the cells in it (ExportWriteHeader,
 * export.c).  The BOF record has the version 0x0406 (1-2-3 2.0), for the
 * export to the format of 1-2-3 1.0 as well.  The records are in the
 * order of a file of 1-2-3 (the order is the one of the asm's
 * LotusFileHeader structure).
 */
#include <geos.h>
#include "lotus123Constant.h"

/* a word of the template, low byte first */
#define W(x)	((x) & 0xff), (((x) >> 8) & 0xff)

const byte LotusFileHeader[] = {

    /* LotusFileHeaderBof */
    W(CODE_BOF), 
    W(2), 
    W(0x0406), 

    /* LotusFileHeaderRange */
    W(CODE_RANGE), 
    W(8), 
    W(0), W(0), W(0), W(0), /* *** will be filled in *** */

    /* LotusFileHeaderCpi */
    W(CODE_CPI), 
    W(6), 
    W(0), 
    W(0), 
    1, 
    0, 

    /* LotusFileHeaderCalcCount */
    W(CODE_CALC_COUNT), 
    W(1), 
    1, /* iteration count */

    /* LotusFileHeaderCalcMode */
    W(CODE_CALC_MODE), 
    W(1), 
    0x0ff, /* automatic recalc */

    /* LotusFileHeaderCalcOrder */
    W(CODE_CALC_ORDER), 
    W(1), 
    0, /* natural recalc */

    /* LotusFileHeaderSplit */
    W(CODE_SPLIT), 
    W(1), 
    0, /* no window split */

    /* LotusFileHeaderSync */
    W(CODE_SYNC), 
    W(1), 
    0x0ff, /* windows synchronized */

    /* LotusFileHeaderWindow1 */
    W(CODE_WINDOW1), 
    W(32), 
    W(0), /* cursor col = 0 */
    W(1), /* cursor row = 1 */
    LOTUS_FORMAT_GENERAL, /* cell format */
    0, /* zero1 */
    W(9), /* col width */
    W(8), /* screen cols */
    W(20), /* screen rows */
    W(0), /* leftmost col */
    W(0), /* top row */
    W(0), /* title cols */
    W(0), /* title rows */
    W(0), /* left title col */
    W(0), /* top title row */
    W(4), /* border width col */
    W(4), /* border width row */
    W(72), /* window width */
    W(0), /* zero2 */

    /* LotusFileHeaderHidvec */
    W(CODE_HIDVEC1), 
    W(32), 
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    

    /* LotusFileHeaderTable */
    W(CODE_TABLE), 
    W(25), 
    0, /* no table */
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), 
    W(0), 

    /* LotusFileHeaderQRange */
    W(CODE_QRANGE), 
    W(25), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    0, /* command */

    /* LotusFileHeaderPRange */
    W(CODE_PRANGE), 
    W(8), 
    W(0x0ffff), /* start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */

    /* LotusFileHeaderUnformatted */
    W(CODE_UNFORMATTED), 
    W(1), 
    0, 

    /* LotusFileHeaderFRange */
    W(CODE_FRANGE), 
    W(8), 
    W(0x0ffff), /* start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */

    /* LotusFileHeaderSRange */
    W(CODE_SRANGE), 
    W(8), 
    W(0x0ffff), /* start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */

    /* LotusFileHeaderKRange */
    W(CODE_KRANGE), 
    W(9), 
    W(0x0ffff), /* start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    0, /* order - descending */

    /* LotusFileHeaderKRange2 */
    W(CODE_KRANGE2), 
    W(9), 
    W(0x0ffff), /* start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    0, /* order - descending */

    /* LotusFileHeaderRRange */
    W(CODE_RRANGES), 
    W(25), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    0, /* command */

    /* LotusFileHeaderMatrixRange */
    W(CODE_MATRIXRANGES), 
    W(40), 
    W(0x0ffff), /* inversion source start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    W(0x0ffff), /* inversion dest start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    W(0x0ffff), /* multiplicand range start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    W(0x0ffff), /* multiplier range start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */
    W(0x0ffff), /* product range start col */
    W(0), /* start row */
    W(0x0ffff), /* end col */
    W(0), /* end row */

    /* LotusFileHeaderHRange */
    W(CODE_HRANGE), 
    W(16), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 

    /* LotusFileHeaderParseRange */
    W(CODE_PARSERANGES), 
    W(16), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 

    /* LotusFileHeaderProtection */
    W(CODE_PROTEC), 
    W(1), 
    0, /* no global protection */

    /* LotusFileHeaderFooter */
    W(CODE_FOOTER), 
    W(242), 
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 

    /* LotusFileHeaderHeader */
    W(CODE_HEADER), 
    W(242), 
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 

    /* LotusFileHeaderSetup */
    W(CODE_SETUP), 
    W(40), 
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 

    /* LotusFileHeaderMargins */
    W(CODE_MARGINS), 
    W(10), 
    W(4), /* left margin */
    W(0x4c), /* right margin */
    W(0x42), /* page length */
    W(2), /* top margin */
    W(2), /* bottom margin */

    /* LotusFileHeaderLabelFmt */
    W(CODE_LABELFMT), 
    W(1), 
    0x27, /* label alignment = left */

    /* LotusFileHeaderTitles */
    W(CODE_TITLES), 
    W(16), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 
    W(0x0ffff), /* range */
    W(0), 
    W(0x0ffff), 
    W(0), 

    /* LotusFileHeaderGraph */
    W(CODE_GRAPH), 
    W(443), /* =01bbh */
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff,
    0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 0x0ff, 
    4, /* running total = 105 */
    0, 0, /* running total = 107 */
    3, 3, 3, 3, 3, 3, /* running total = 113 */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    
    0x71, 0x71, /* running total = 435 */
    1, /* running total = 436 */
    0, 0, 0, 0, 0, 0, 0, /* running total = 443 */
};

_Static_assert(sizeof(LotusFileHeader) == LOTUS_HEADER_SIZE,
	       "the header template is 1390 bytes");
