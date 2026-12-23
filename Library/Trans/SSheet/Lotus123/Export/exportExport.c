/*
 * exportExport.c -- after exportExport.asm: the export of the cell types to
 * Lotus records: ExportProcessSingleCell with ExportInitCellInfo (the
 * format byte, the column and the row of the cell header),
 * ExportProcessString (a label), ExportProcessConstant (a number),
 * ExportProcessFormula (a formula with its value) and ExportProcessEmpty
 * (a blank).  The cell is the entry of the transfer item in f->entryBuf.
 * The cells of the other types (names, charts) make no record.
 *
 * Kept as the asm has it: a text starts with the justification character
 * (the first character of the text if it is ', " or ^, else ' is written
 * and the text is not skipped), the | and \ of an imported label stay in
 * the text; a text has 239 characters at most with the null.
 */
#include <geos.h>
#include <string.h>
#include <math.h>
#include "lotus123Constant.h"

#define CELL_OFFSET	12		/* sizeof(SSMetaEntry): the cell follows */

/* ExportInitCellInfo: the cell header of the record */
static void
ExportInitCellInfo(LotusExport *f)
{
    byte *d = ESF_DATA(f);

    d[0] = LOTUS_FORMAT_GENERAL;
    d[1] = (byte) f->curCol;
    d[2] = (byte) (f->curCol >> 8);
    d[3] = (byte) f->curRow;
    d[4] = (byte) (f->curRow >> 8);
}

/* a text: ExportMapFormat, ExportTranslateText, ExportProcessString */
static void
ExportProcessString(LotusExport *f, const byte *text)
{
    byte *d = ESF_DATA(f) + 5;
    word len;

    if (*text == '\'' || *text == '"' || *text == '^')
	*d++ = *text++;
    else
	*d++ = '\'';			/* the default: left justified */
    len = (word) (1 + ExportTranslateText(text, LOTUS_MAX_STRING_LEN - 1, d));
    ExportWriteRecord(f, CODE_LABEL, (word) (len + 5));
}

/* a number: the float of the cell as an IEEE 64 bit number */
static void
ExportNumber(const byte *num80, byte *dest)
{
    FloatNum n;
    double d;

    memcpy(&n, num80, FPSIZE);
    FloatPushNumber(&n);
    FloatGeos80ToIEEE64(&d);
    memcpy(dest, &d, FPSIZE_IEEE64);
}

static void
ExportProcessConstant(LotusExport *f, const byte *num80)
{
    ExportNumber(num80, ESF_DATA(f) + 5);
    ExportWriteRecord(f, CODE_NUMBER, 13);
}

/* a formula: the value (zero unless the formula has a number), the size of
 * the formula and the formula in Lotus' postfix */
static void
ExportProcessFormula(LotusExport *f, const byte *cell, word cellSize)
{
    byte *d = ESF_DATA(f);
    word pos = 5, end, tokensSize;

    if (cell[CF_RETURN_OFFSET] == RT_VALUE_)
	ExportNumber(cell + CF_CURRENT_OFFSET, d + pos);
    else
	memset(d + pos, 0, FPSIZE_IEEE64);
    pos += FPSIZE_IEEE64;
    tokensSize = cellSize > CELL_FORMULA_SIZE ?
		    (word) (cellSize - CELL_FORMULA_SIZE) : 0;
    end = ExportFormulaCalcInfixToLotusPostfix(f, cell + CELL_FORMULA_SIZE,
					       tokensSize, (word) (pos + 2));
    d[pos] = (byte) (end - pos - 2);
    d[pos + 1] = (byte) ((end - pos - 2) >> 8);
    ExportWriteRecord(f, CODE_FORMULA, (word) (end - pos - 2 + 5 + 8 + 2));
}

/***********************************************************************
 *		ExportProcessSingleCell
 ***********************************************************************
 * SYNOPSIS:	Write the record of the cell in the entry
 ***********************************************************************/
void
ExportProcessSingleCell(LotusExport *f)
{
    const byte *cell = f->entryBuf + CELL_OFFSET;
    word cellSize = f->entrySize > CELL_OFFSET ?
		    (word) (f->entrySize - CELL_OFFSET) : 0;

    ExportInitCellInfo(f);
    switch (cell[CC_TYPE_OFFSET]) {
    case CT_TEXT_:
	ExportProcessString(f, cell + CELL_TEXT_SIZE);
	break;
    case CT_CONSTANT_:
	ExportProcessConstant(f, cell + CELL_COMMON_SIZE);
	break;
    case CT_FORMULA_:
	ExportProcessFormula(f, cell, cellSize);
	break;
    case CT_EMPTY_:
	ExportWriteRecord(f, CODE_BLANK, 5);
	break;
    }
}
