/*
 * import.c -- after import.asm: the import of a Lotus 1-2-3 file into a
 * spreadsheet transfer item: TransGetFormat (is it a Lotus file, and which
 * version), TransImport, and the processing of the records
 * (ImportCallProcessingRoutine with the tables of the opcodes of the asm,
 * LotusRecordProcessingRoutineLookup1 and 2) and of the records that are
 * only checked (ImportProcessLabelFmt, CheckZeroFF, CheckOneTwo).
 *
 * The state the asm routines shared in the stack frame of TransImport
 * (ImportStackFrame, `.enter inherit') is the LotusImport of
 * lotus123Constant.h.  What the asm left to chance and the port decides:
 *   - the float stack the conversion of the numbers needs (FloatInit) is
 *     made here: the asm used the one of its caller;
 *   - a record shorter than its cell header (a number, a label or a
 *     formula) is TE_INVALID_FORMAT (the asm read what followed it).
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lotus123Constant.h"
#include "transCommonGlobal.h"

/***********************************************************************
 *		TransGetFormat
 ***********************************************************************
 * SYNOPSIS:	Determine if the file is of Lotus 1-2-3 format: the BOF
 *		record, the version 0x0404 or 0x0405 (format 0, 1-2-3
 *		1.0 or 1A), 0x0406 (format 1, 2.0 to 2.3), or a record of
 *		0x1a bytes of the version 0x1000 and the word 4 (version
 *		3, format 2)
 * RETURN:	TE_NO_ERROR; *formatNumber the format or NO_IDEA_FORMAT
 ***********************************************************************/
TransError
TransGetFormat(FileHandle file, word *formatNumber)
{
    byte h[8];
    word bof, bofSize, version, extra;

    *formatNumber = NO_IDEA_FORMAT;
    if (FileRead(file, h, sizeof(h), FALSE) != sizeof(h))
	return TE_NO_ERROR;
    bof = (word) (h[0] | (h[1] << 8));
    bofSize = (word) (h[2] | (h[3] << 8));
    version = (word) (h[4] | (h[5] << 8));
    extra = (word) (h[6] | (h[7] << 8));
    if (bof != 0)
	return TE_NO_ERROR;
    if (bofSize == 2) {
	if (version < 0x0404 || version > 0x0406)
	    return TE_NO_ERROR;
	*formatNumber = (version == 0x0406) ? 1 : 0;
    } else if (bofSize == 0x1a && version == 0x1000 && extra == 4) {
	*formatNumber = 2;			/* version 3 */
    }
    return TE_NO_ERROR;
}

/***********************************************************************
 *		The handlers of the records
 ***********************************************************************
 * PASS:	f->rec the data of the record, f->recSize its size
 * RETURN:	the TransError
 ***********************************************************************/
static TransError
ImportIgnoreRecord(LotusImport *f)
{
    (void) f;
    return TE_NO_ERROR;
}

/* the label alignment: ', " or ^ (the asm's ImportProcessLabelFmt) */
static TransError
ImportProcessLabelFmt(LotusImport *f)
{
    byte b = f->rec[0];

    return (b == 0x27 || b == 0x22 || b == 0x5e) ? TE_NO_ERROR :
						   TE_INVALID_FORMAT;
}

static TransError
CheckZeroFF(LotusImport *f)
{
    byte b = f->rec[0];

    return (b == 0 || b == 0xff) ? TE_NO_ERROR : TE_INVALID_FORMAT;
}

static TransError
CheckOneTwo(LotusImport *f)
{
    byte b = f->rec[0];

    return (b == 1 || b == 2) ? TE_NO_ERROR : TE_INVALID_FORMAT;
}

typedef TransError (*RecordHandler)(LotusImport *f);

/* an entry of the tables: the length of the record (-1 any), the routine */
typedef struct {
    sword		length;
    RecordHandler	handler;
} RecordEntry;

#define VAR	-1
#define IGN	ImportIgnoreRecord

/* LotusRecordProcessingRoutineLookup1: the opcodes 0 to 0x4b (the asm's
 * entries -1, -1 are an ignored record of any length) */
static const RecordEntry Lookup1[CODE_WKSPWORD + 1] = {
    [CODE_BOF]		= { VAR, IGN },
    [CODE_EOF]		= { 0, IGN },
    [CODE_CALC_MODE]	= { 1, IGN },
    [CODE_CALC_ORDER]	= { VAR, IGN },
    [CODE_SPLIT]	= { VAR, IGN },
    [CODE_SYNC]		= { VAR, IGN },
    [CODE_RANGE]	= { 8, IGN },
    [CODE_WINDOW1]	= { VAR, IGN },
    [CODE_COLW1]	= { 3, IGN },
    [CODE_WINDOW2]	= { VAR, IGN },
    [CODE_COLW2]	= { 3, IGN },
    [CODE_NAME]		= { VAR, ImportProcessName },
    [CODE_BLANK]	= { 5, IGN },
    [CODE_INTEGER]	= { 7, ImportProcessInteger },
    [CODE_NUMBER]	= { VAR, ImportProcessNumber },
    [CODE_LABEL]	= { VAR, ImportProcessLabel },
    [CODE_FORMULA]	= { VAR, ImportProcessFormula },
    [0x11 ... 0x17]	= { VAR, IGN },
    [CODE_TABLE]	= { 25, IGN },
    [CODE_QRANGE]	= { 25, IGN },
    [CODE_PRANGE]	= { 8, IGN },
    [CODE_SRANGE]	= { 8, IGN },
    [CODE_FRANGE]	= { 8, IGN },
    [CODE_KRANGE]	= { 9, IGN },
    [0x1e]		= { VAR, IGN },
    [0x1f]		= { VAR, IGN },
    [CODE_HRANGE]	= { 16, IGN },
    [0x21]		= { VAR, IGN },
    [0x22]		= { VAR, IGN },
    [CODE_KRANGE2]	= { 9, IGN },
    [CODE_PROTEC]	= { 1, IGN },
    [CODE_FOOTER]	= { VAR, IGN },
    [CODE_HEADER]	= { VAR, IGN },
    [CODE_SETUP]	= { VAR, IGN },
    [CODE_MARGINS]	= { 10, IGN },
    [CODE_LABELFMT]	= { 1, ImportProcessLabelFmt },
    [CODE_TITLES]	= { 16, IGN },
    [0x2b]		= { VAR, IGN },
    [0x2c]		= { VAR, IGN },
    [CODE_GRAPH]	= { VAR, IGN },
    [CODE_NGRAPH]	= { VAR, IGN },
    [CODE_CALC_COUNT]	= { 1, IGN },
    [CODE_UNFORMATTED]	= { 1, CheckZeroFF },
    [CODE_CURSORW12]	= { 1, CheckOneTwo },
    [CODE_WINDOW]	= { 144, IGN },
    [CODE_STRING]	= { VAR, IGN },
    [0x34 ... 0x36]	= { VAR, IGN },
    [CODE_LOCK_PASSWORD] = { 4, IGN },
    [CODE_LOCKED]	= { 1, IGN },
    [0x39 ... 0x3b]	= { VAR, IGN },
    [CODE_QUERY]	= { 127, IGN },
    [CODE_QUERYNAME]	= { 16, IGN },
    [CODE_PRINT]	= { 679, IGN },
    [CODE_PRINTNAME]	= { 16, IGN },
    [CODE_GRAPH2]	= { 499, IGN },
    [CODE_GRAPHNAME]	= { 16, IGN },
    [CODE_ZOOM]		= { 9, IGN },
    [0x43]		= { 2, IGN },		/* SYM_SPLIT */
    [CODE_NSROWS]	= { 2, IGN },
    [CODE_NSCOLS]	= { 2, IGN },
    [CODE_RULER]	= { 25, IGN },
    [CODE_NNAME]	= { 25, IGN },
    [CODE_ACOMM]	= { 65, IGN },
    [CODE_AMACRO]	= { 8, IGN },
    [CODE_PARSE]	= { 16, IGN },
    [CODE_WKSPWORD]	= { 4, IGN },
};

/* LotusRecordProcessingRoutineLookup2: the opcodes 0x64 to 0x6b */
static const RecordEntry Lookup2[CODE_MYSTERY - CODE_HIDVEC1 + 1] = {
    [CODE_HIDVEC1 - CODE_HIDVEC1]	= { 32, IGN },
    [CODE_HIDVEC2 - CODE_HIDVEC1]	= { 32, IGN },
    [CODE_PARSERANGES - CODE_HIDVEC1]	= { 16, IGN },
    [CODE_RRANGES - CODE_HIDVEC1]	= { 25, IGN },
    [0x68 - CODE_HIDVEC1]		= { VAR, IGN },
    [CODE_MATRIXRANGES - CODE_HIDVEC1]	= { 40, IGN },
    [0x6a - CODE_HIDVEC1]		= { VAR, IGN },
    [CODE_MYSTERY - CODE_HIDVEC1]	= { VAR, IGN },
};

/***********************************************************************
 *		ImportCallProcessingRoutine
 ***********************************************************************
 * SYNOPSIS:	Read a record and process it: the opcode and the length
 *		of the record come from the file, the opcode selects the
 *		length that is valid (a record of another length is
 *		TE_INVALID_FORMAT) and the routine; the records of the
 *		cell pointer index (0x96) and of the style (0x9d) are
 *		ignored, any other opcode is TE_INVALID_FORMAT
 * RETURN:	TE_NO_ERROR with *opcode, or the TransError
 ***********************************************************************/
static TransError
ImportCallProcessingRoutine(LotusImport *f, word *opcode)
{
    word op, len;
    const RecordEntry *e;
    RecordHandler handler;
    TransError err;

    if ((err = ImportInputGetWord(f, &op)) != TE_NO_ERROR)
	return err;
    if (op <= CODE_WKSPWORD) {
	e = &Lookup1[op];
    } else if (op >= CODE_HIDVEC1 && op <= CODE_MYSTERY) {
	e = &Lookup2[op - CODE_HIDVEC1];
    } else if (op == CODE_CPI || op == CODE_STYLE) {
	static const RecordEntry ignore = { VAR, ImportIgnoreRecord };

	e = &ignore;
    } else {
	return TE_INVALID_FORMAT;
    }
    if ((err = ImportInputGetWord(f, &len)) != TE_NO_ERROR)
	return err;
    if (e->length != VAR && len != (word) e->length)
	return TE_INVALID_FORMAT;
    handler = e->handler;
    if ((err = ImportInputBufferLotusRecord(f, len)) == TE_NO_ERROR)
	err = handler(f);
    ImportInputClearLotusRecord(f);
    if (err != TE_NO_ERROR)
	return err;
    *opcode = op;
    return TE_NO_ERROR;
}

/***********************************************************************
 *		TransImport
 ***********************************************************************
 * SYNOPSIS:	Import a Lotus 1-2-3 file into a spreadsheet transfer
 *		item: the records until the end of file record (a file
 *		that ends without one is TE_FILE_READ), the scrap is
 *		the rows and columns of the cells
 * RETURN:	the TransError; result its chain (CIF_SPREADSHEET)
 ***********************************************************************/
TransError
TransImport(ImportFrame *frame, TransImportResult *result)
{
    LotusImport *f;
    TransError err;
    word op;

    f = calloc(1, sizeof(LotusImport));
    if (!f)
	return TE_OUT_OF_MEMORY;
    f->endRow = f->endCol = 0xffff;
    SSMetaInitForStorage(&f->ss, frame->IF_transferVMFile, NullOptr);
    f->cache = InputCacheAttach(frame->IF_sourceFile);
    if (!f->cache) {
	free(f);
	return TE_OUT_OF_MEMORY;
    }
    FloatInit(FP_DEFAULT_STACK_SIZE, FLOAT_STACK_GROW);
    do {
	err = ImportCallProcessingRoutine(f, &op);
    } while (err == TE_NO_ERROR && op != CODE_EOF);
    FloatExit();
    if (err == TE_NO_ERROR) {
	SSMetaSetScrapSize(&f->ss, (word) (f->endRow + 1),
			   (word) (f->endCol + 1));
	result->TIR_transferVMChain =
	    VMCHAIN_MAKE_FROM_VM_BLOCK(f->ss.SSMDAS_hdrBlkVMHan);
	result->TIR_clipboardFormat = CIF_SPREADSHEET;
	result->TIR_manufacturerID = MANUFACTURER_ID_GEOWORKS;
	result->TIR_customMsg = 0;
    }
    InputCacheDestroy(f->cache);
    free(f);
    return err;
}
