/*
 * importCell.c -- after importCell.asm: the processing of the records of a
 * Lotus file that make cells: ImportProcessInteger and
 * ImportProcessNumber (a constant cell), ImportProcessLabel (a text
 * cell, with the justification character of the label as the first
 * character of the text), ImportProcessFormula (a formula cell with the
 * value Lotus calculated and the formula converted to GeoCalc's tokens,
 * importPostfixToInfix.c) and ImportProcessName (the names are not
 * imported).  The cells are built in a byte buffer at the DOS16 offsets
 * of CellCommon, CellConstant and CellFormula (lotus123Constant.h).
 * The attributes of the cells (the format byte of the cell header) are
 * not imported (the asm's ImportMapFormat does nothing).
 *
 * What the asm left to chance and the port decides: a record shorter than
 * the cell header and the value is TE_INVALID_FORMAT.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lotus123Constant.h"

#define CELL_HDR_SIZE	5		/* LotusCellInfo: format, col, row */

static word
GetWord(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

/* ImportTranslateCellHdr: the column and row of the cell (the format is
 * not mapped) */
static void
ImportTranslateCellHdr(LotusImport *f)
{
    f->ss.SSMDAS_col = GetWord(f->rec + 1);
    f->ss.SSMDAS_row = GetWord(f->rec + 3);
}

/* an IEEE 64 bit number of the file as the 80 bit number of the cell */
static void
Ieee64ToGeos80(const byte *src, byte *dest)
{
    double d;
    FloatNum n;

    memcpy(&d, src, sizeof(d));
    FloatIEEE64ToGeos80(&d);
    memset(&n, 0, sizeof(n));
    FloatPopNumber(&n);
    memcpy(dest, &n, FPSIZE);
}

/***********************************************************************
 *		ImportProcessName
 ***********************************************************************
 * SYNOPSIS:	A Lotus name record: not imported
 ***********************************************************************/
TransError
ImportProcessName(LotusImport *f)
{
    (void) f;
    return TE_NO_ERROR;
}

/* the cell of a number: ImportSaveNumber */
static TransError
ImportSaveNumber(LotusImport *f, const byte *value80)
{
    byte *cell = calloc(1, CELL_CONSTANT_SIZE);

    if (!cell)
	return TE_OUT_OF_MEMORY;
    cell[CC_TYPE_OFFSET] = CT_CONSTANT_;
    memcpy(cell + CELL_COMMON_SIZE, value80, FPSIZE);
    ImportSaveCell(f, CELL_CONSTANT_SIZE, cell);
    free(cell);
    return TE_NO_ERROR;
}

/***********************************************************************
 *		ImportProcessInteger
 ***********************************************************************
 * SYNOPSIS:	A cell with a 16 bit integer (the record is 7 bytes)
 ***********************************************************************/
TransError
ImportProcessInteger(LotusImport *f)
{
    FloatNum n;
    byte v[FPSIZE];

    ImportTranslateCellHdr(f);
    FloatWordToFloat((sword) GetWord(f->rec + CELL_HDR_SIZE));
    memset(&n, 0, sizeof(n));
    FloatPopNumber(&n);
    memcpy(v, &n, FPSIZE);
    return ImportSaveNumber(f, v);
}

/***********************************************************************
 *		ImportProcessNumber
 ***********************************************************************
 * SYNOPSIS:	A cell with an IEEE 64 bit number
 ***********************************************************************/
TransError
ImportProcessNumber(LotusImport *f)
{
    byte v[FPSIZE];

    if (f->recSize < CELL_HDR_SIZE + FPSIZE_IEEE64)
	return TE_INVALID_FORMAT;
    ImportTranslateCellHdr(f);
    Ieee64ToGeos80(f->rec + CELL_HDR_SIZE, v);
    return ImportSaveNumber(f, v);
}

/***********************************************************************
 *		ImportProcessLabel
 ***********************************************************************
 * SYNOPSIS:	A cell with a text: the record has the justification
 *		character (| \ ' " or ^, anything else is
 *		TE_INVALID_FORMAT), the text and a null; a record
 *		without text makes no cell; the text is translated to the
 *		GEOS character set; the first character of the text of
 *		the cell is the justification character
 ***********************************************************************/
TransError
ImportProcessLabel(LotusImport *f)
{
    word cx, size;
    byte *cell, fmt;

    if (f->recSize < CELL_HDR_SIZE)
	return TE_INVALID_FORMAT;
    cx = f->recSize - CELL_HDR_SIZE;	/* format, text and null */
    if (cx < 2)
	return TE_NO_ERROR;		/* no text: no cell */
    size = cx + CELL_TEXT_SIZE;
    if (size > CELL_TEXT_BUFFER_SIZE_)
	return TE_IMPORT_ERROR;
    ImportTranslateCellHdr(f);
    fmt = f->rec[CELL_HDR_SIZE];
    if (fmt != 0x7c && fmt != 0x5c && fmt != 0x27 && fmt != 0x22 &&
	fmt != 0x5e)
	return TE_INVALID_FORMAT;
    cell = calloc(1, size);
    if (!cell)
	return TE_OUT_OF_MEMORY;
    cell[CC_TYPE_OFFSET] = CT_TEXT_;
    cell[CELL_COMMON_SIZE] = fmt;
    ImportTranslateText(f->rec + CELL_HDR_SIZE + 1, (word) (cx - 1),
			MAX_CELL_TEXT_LENGTH_ - 1,
			cell + CELL_COMMON_SIZE + 1);
    ImportSaveCell(f, size, cell);
    free(cell);
    return TE_NO_ERROR;
}

/***********************************************************************
 *		ImportProcessFormula
 ***********************************************************************
 * SYNOPSIS:	A cell with a formula: the cell header, the value Lotus
 *		calculated (an IEEE 64 bit number), the size of the
 *		formula and the formula in Lotus' postfix tokens.  The
 *		cell has the value as the number of the result
 *		(ReturnType RT_VALUE for any function) and the formula
 *		in GeoCalc's infix tokens, which end with the end of
 *		expression token.  A formula that does not fit the cell
 *		buffer becomes the error function (the asm's
 *		ImportStoreErrFunction), a formula that is not valid
 *		(a token Lotus does not have, a missing operand) is
 *		TE_IMPORT_ERROR.
 ***********************************************************************/
TransError
ImportProcessFormula(LotusImport *f)
{
    byte *cell;
    TransError err;
    word size;

    if (f->recSize < CELL_HDR_SIZE + FPSIZE_IEEE64 + 2)
	return TE_INVALID_FORMAT;
    ImportTranslateCellHdr(f);
    cell = calloc(1, CELL_FORMULA_BUFFER_SIZE_);
    if (!cell)
	return TE_OUT_OF_MEMORY;
    cell[CC_TYPE_OFFSET] = CT_FORMULA_;
    Ieee64ToGeos80(f->rec + CELL_HDR_SIZE, cell + CF_CURRENT_OFFSET);
    f->out = cell;
    f->outPos = CELL_FORMULA_SIZE;
    err = ImportFormulaLotusPostfixToCalcInfix(f,
				f->rec + CELL_HDR_SIZE + FPSIZE_IEEE64 + 2,
				(word) (f->recSize - CELL_HDR_SIZE -
					FPSIZE_IEEE64 - 2));
    if (err == TE_NO_ERROR) {
	if (ImportStosb(f, PARSER_TOKEN_END_OF_EXPRESSION))
	    ImportStosb(f, PARSER_TOKEN_END_OF_EXPRESSION);
	cell[CF_RETURN_OFFSET] = RT_VALUE_;
	size = (word) (f->outPos - CELL_FORMULA_SIZE);
	cell[CF_FORMULASIZE_OFFSET] = (byte) size;
	cell[CF_FORMULASIZE_OFFSET + 1] = (byte) (size >> 8);
	ImportSaveCell(f, f->outPos, cell);
    }
    free(cell);
    f->out = NULL;
    return err;
}
