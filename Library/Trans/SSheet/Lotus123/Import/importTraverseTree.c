/*
 * importTraverseTree.c -- after importTraverseTree.asm: the second step of
 * the conversion of a Lotus formula to GeoCalc's tokens
 * (importPostfixToInfix.c builds the tree): the traversal of the tree,
 * which writes the tokens of the expression in infix order into the
 * buffer of the cell (f->out at f->outPos), the translation of the
 * operands (numbers, cell references, ranges, strings), of the operators
 * and of the functions.  Every store checks that the buffer
 * (CELL_FORMULA_BUFFER_SIZE_) is large enough, and if it is not, the formula
 * becomes the error function (ImportStoreErrFunction) and the traversal
 * returns TRUE.
 *
 * Kept as the asm has it: the unary NOT is translated as the negation (the
 * asm's test of UMINUS has the same branch for both), the Lotus functions
 * GeoCalc has no function for (@ISNA, @CELLPOINTER, the database
 * functions, @CELL, @S, @CALL and the like) are the error function with
 * their arguments, the function results are all of the type value (the
 * return types the asm computed are not used by its caller).
 */
#include <geos.h>
#include <string.h>
#include <math.h>
#include <parse.h>
#include "lotus123Constant.h"

#define NOFUNC	0xffff			/* a function GeoCalc does not have */

/* ImportTranslateFunctionEquivTable: the GeoCalc function of the Lotus
 * functions 0x1f to 0x79 */
static const word ImportTranslateFunctionEquiv[LOTUS_FUNCTION_DDB -
					       LOTUS_FUNCTION_NA + 1] = {
    FUNCTION_ID_NA,
    FUNCTION_ID_ERR,
    FUNCTION_ID_ABS,
    FUNCTION_ID_INT,
    FUNCTION_ID_SQRT,
    FUNCTION_ID_LOG,
    FUNCTION_ID_LN,
    FUNCTION_ID_PI,
    FUNCTION_ID_SIN,
    FUNCTION_ID_COS,
    FUNCTION_ID_TAN,
    FUNCTION_ID_ATAN2,
    FUNCTION_ID_ATAN,
    FUNCTION_ID_ASIN,
    FUNCTION_ID_ACOS,
    FUNCTION_ID_EXP,
    FUNCTION_ID_MOD,
    FUNCTION_ID_CHOOSE,
    NOFUNC,	/* ISNA */
    FUNCTION_ID_ISERR,
    FUNCTION_ID_FALSE,
    FUNCTION_ID_TRUE,
    FUNCTION_ID_RANDOM,
    FUNCTION_ID_DATE,
    FUNCTION_ID_TODAY,
    FUNCTION_ID_PMT,
    FUNCTION_ID_PV,
    FUNCTION_ID_FV,
    FUNCTION_ID_IF,
    FUNCTION_ID_DAY,
    FUNCTION_ID_MONTH,
    FUNCTION_ID_YEAR,
    FUNCTION_ID_ROUND,
    FUNCTION_ID_TIME,
    FUNCTION_ID_HOUR,
    FUNCTION_ID_MINUTE,
    FUNCTION_ID_SECOND,
    FUNCTION_ID_ISNUMBER,
    FUNCTION_ID_ISSTRING,
    FUNCTION_ID_LENGTH,
    FUNCTION_ID_VALUE,
    FUNCTION_ID_STRING,
    FUNCTION_ID_MID,
    FUNCTION_ID_CHAR,
    FUNCTION_ID_CODE,
    FUNCTION_ID_FIND,
    FUNCTION_ID_DATEVALUE,
    FUNCTION_ID_TIMEVALUE,
    NOFUNC,	/* CELL POINTER */
    FUNCTION_ID_SUM,
    FUNCTION_ID_AVG,
    FUNCTION_ID_COUNT,
    FUNCTION_ID_MIN,
    FUNCTION_ID_MAX,
    FUNCTION_ID_VLOOKUP,
    FUNCTION_ID_NPV,
    FUNCTION_ID_VARP,
    FUNCTION_ID_STDP,
    FUNCTION_ID_IRR,
    FUNCTION_ID_HLOOKUP,
    NOFUNC,	/* DSUM */
    NOFUNC,	/* DAVG */
    NOFUNC,	/* DCNT */
    NOFUNC,	/* DMIN */
    NOFUNC,	/* DMAX */
    NOFUNC,	/* DVAR */
    NOFUNC,	/* DSTD */
    FUNCTION_ID_INDEX,
    FUNCTION_ID_COLS,
    FUNCTION_ID_ROWS,
    FUNCTION_ID_REPEAT,
    FUNCTION_ID_UPPER,
    FUNCTION_ID_LOWER,
    FUNCTION_ID_LEFT,
    FUNCTION_ID_RIGHT,
    FUNCTION_ID_REPLACE,
    FUNCTION_ID_PROPER,
    NOFUNC,	/* CELL */
    FUNCTION_ID_TRIM,
    FUNCTION_ID_CLEAN,
    NOFUNC,	/* S */
    FUNCTION_ID_N,
    FUNCTION_ID_EXACT,	/* EXACT */
    NOFUNC,	/* CALL */
    NOFUNC,	/* APP */
    FUNCTION_ID_RATE,
    FUNCTION_ID_TERM,
    FUNCTION_ID_CTERM,
    FUNCTION_ID_SLN,
    FUNCTION_ID_SYD,
    FUNCTION_ID_DDB,
};

/* GeoCalcBinaryOpEquivTable: the operators of Lotus 9 to 0x13 */
static const byte GeoCalcBinaryOpEquiv[] = {
    OP_ADDITION,
    OP_SUBTRACTION,
    OP_MULTIPLICATION,
    OP_DIVISION,
    OP_EXPONENTIATION,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_LESS_THAN_OR_EQUAL,
    OP_GREATER_THAN_OR_EQUAL,
    OP_LESS_THAN,
    OP_GREATER_THAN
};

/***********************************************************************
 *		ImportStoreErrFunction
 ***********************************************************************
 * SYNOPSIS:	The formula did not fit: it is the function ERR, written
 *		at the start of the formula
 ***********************************************************************/
static void
ImportStoreErrFunction(LotusImport *f)
{
    word pos = CELL_FORMULA_SIZE;

    f->out[pos++] = PARSER_TOKEN_FUNCTION;
    f->out[pos++] = (byte) FUNCTION_ID_ERR;
    f->out[pos++] = (byte) (FUNCTION_ID_ERR >> 8);
    f->out[pos++] = PARSER_TOKEN_CLOSE_FUNCTION;
    f->outPos = pos;
}

/***********************************************************************
 *		ImportStosb, ImportStosw
 ***********************************************************************
 * SYNOPSIS:	Store a byte or a word in the formula if it fits (the
 *		macros of lotus123Macro.def)
 * RETURN:	TRUE if it did not (the formula is the error function)
 ***********************************************************************/
Boolean
ImportStosb(LotusImport *f, byte b)
{
    if (f->outPos > CELL_FORMULA_BUFFER_SIZE_ - 1) {
	ImportStoreErrFunction(f);
	return TRUE;
    }
    f->out[f->outPos++] = b;
    return FALSE;
}

static Boolean
ImportStosw(LotusImport *f, word w)
{
    if (f->outPos > CELL_FORMULA_BUFFER_SIZE_ - 2) {
	ImportStoreErrFunction(f);
	return TRUE;
    }
    f->out[f->outPos++] = (byte) w;
    f->out[f->outPos++] = (byte) (w >> 8);
    return FALSE;
}

/* ImportGetChild: the child number i of the node */
static word
ImportGetChild(LotusImport *f, word node, word i)
{
    word child = f->nodes[node].childOffset;

    while (i--)
	child = f->nodes[child].siblingOffset;
    return child;
}

/***********************************************************************
 *		ImportTranslateCellReference
 ***********************************************************************
 * SYNOPSIS:	A cell reference of Lotus (two words: the column and the
 *		row) into a CellReference.  Lotus uses 14 bits, the most
 *		significant bit of a word is the absolute/relative flag
 *		(it is the other way round in GeoCalc).  The files that
 *		Quattro Pro exports do not sign extend negative references
 *		properly: the bit 7 of the low byte (the bit 5 of the high
 *		byte) of the column is its sign, for the row the bit 5 of
 *		the high byte is, and the bit 4 is when the row of this
 *		cell added to the reference (its low 13 bits) is not a
 *		valid row (below 8192).
 * PASS:	ref the 4 bytes in the stream
 * RETURN:	TRUE if the buffer is too small
 ***********************************************************************/
static Boolean
ImportTranslateCellReference(LotusImport *f, const byte *ref)
{
    word col, row, ah;

    if (f->outPos >= CELL_FORMULA_BUFFER_SIZE_ - 1 - 4) {
	ImportStoreErrFunction(f);
	return TRUE;
    }
    f->out[f->outPos++] = PARSER_TOKEN_CELL;
    col = (word) (ref[0] | (ref[1] << 8));
    row = (word) (ref[2] | (ref[3] << 8));
    if (col & (0x80 | (0x20 << 8)))
	col |= 0x7f << 8;
    ah = row >> 8;
    if (ah & 0x20) {
	row |= 0x60 << 8;
    } else if (ah & 0x10) {
	sword r = (sword) ((row & 0x1fff) + f->ss.SSMDAS_row);

	if (r >= 8192)
	    row |= 0x60 << 8;
    }
    col ^= 0x8000;
    row ^= 0x8000;
    f->out[f->outPos++] = (byte) row;
    f->out[f->outPos++] = (byte) (row >> 8);
    f->out[f->outPos++] = (byte) col;
    f->out[f->outPos++] = (byte) (col >> 8);
    return FALSE;
}

/* a number into the formula: the 80 bit float of an operand */
static Boolean
ImportStoreNumber(LotusImport *f)
{
    if (f->outPos + FPSIZE >= CELL_FORMULA_BUFFER_SIZE_) {
	ImportStoreErrFunction(f);
	return TRUE;
    }
    return FALSE;
}

/***********************************************************************
 *		ImportTranslateOperand
 ***********************************************************************
 * SYNOPSIS:	An operand: a constant (a number), a variable (a cell
 *		reference), a range (two of them with the range operator
 *		between), a 2 byte integer (a number) or a string
 * RETURN:	TRUE on an error
 ***********************************************************************/
static Boolean
ImportTranslateOperand(LotusImport *f, word node)
{
    const ImportFormulaNode *n = &f->nodes[node];
    const byte *p = f->stream + n->tokenOffset + 1;	/* the operand */
    FloatNum num;

    switch (n->token) {
    case LOTUS_FUNCTION_CONSTANT: {
	double d;

	if (ImportStosb(f, PARSER_TOKEN_NUMBER) || ImportStoreNumber(f))
	    return TRUE;
	memcpy(&d, p, sizeof(d));
	FloatIEEE64ToGeos80(&d);
	memset(&num, 0, sizeof(num));
	FloatPopNumber(&num);
	memcpy(f->out + f->outPos, &num, FPSIZE);
	f->outPos += FPSIZE;
	return FALSE;
    }
    case LOTUS_FUNCTION_VARIABLE:
	return ImportTranslateCellReference(f, p);
    case LOTUS_FUNCTION_RANGE:
	if (ImportTranslateCellReference(f, p))
	    return TRUE;
	if (ImportStosw(f, (OP_RANGE_SEPARATOR << 8) | PARSER_TOKEN_OPERATOR))
	    return TRUE;
	return ImportTranslateCellReference(f, p + 4);
    case LOTUS_FUNCTION_2BYTE_INT:
	if (ImportStosb(f, PARSER_TOKEN_NUMBER) || ImportStoreNumber(f))
	    return TRUE;
	FloatWordToFloat((sword) (word) (p[0] | (p[1] << 8)));
	memset(&num, 0, sizeof(num));
	FloatPopNumber(&num);
	memcpy(f->out + f->outPos, &num, FPSIZE);
	f->outPos += FPSIZE;
	return FALSE;
    default: {					/* LOTUS_FUNCTION_STR_CONST */
	word cx = 0;

	if (ImportStosb(f, PARSER_TOKEN_STRING))
	    return TRUE;
	while (p[cx])
	    cx++;
	if (f->outPos + cx + 2 >= CELL_FORMULA_BUFFER_SIZE_) {
	    ImportStoreErrFunction(f);
	    return TRUE;
	}
	f->out[f->outPos++] = (byte) cx;
	f->out[f->outPos++] = (byte) (cx >> 8);
	memcpy(f->out + f->outPos, p, cx);
	f->outPos += cx;
	return FALSE;
    }
    }
}

/* ImportTranslateFunction: the function token and its id (the error
 * function for the ones GeoCalc has not) */
static Boolean
ImportTranslateFunction(LotusImport *f, word node)
{
    byte token = f->nodes[node].token;
    word id = NOFUNC;

    if (ImportStosb(f, PARSER_TOKEN_FUNCTION))
	return TRUE;
    if (token >= LOTUS_FUNCTION_NA && token <= LOTUS_FUNCTION_DDB)
	id = ImportTranslateFunctionEquiv[token - LOTUS_FUNCTION_NA];
    if (id == NOFUNC)
	id = FUNCTION_ID_ERR;
    return ImportStosw(f, id);
}

/***********************************************************************
 *		ImportFormulaTraverseTree
 ***********************************************************************
 * SYNOPSIS:	Translate the node and its children
 * RETURN:	TRUE on an error (the buffer is too small)
 ***********************************************************************/
Boolean
ImportFormulaTraverseTree(LotusImport *f, word node)
{
    const ImportFormulaNode *n = &f->nodes[node];
    word i;

    switch (n->tokenType) {
    case IMPORT_OPERAND:
	return ImportTranslateOperand(f, node);

    case IMPORT_UNARY_OP:
	if (n->token != LOTUS_FUNCTION_UPLUS) {
	    /* (the unary NOT is the negation too) */
	    if (ImportStosb(f, PARSER_TOKEN_OPERATOR) ||
		ImportStosb(f, OP_NEGATION))
		return TRUE;
	}
	return ImportFormulaTraverseTree(f, ImportGetChild(f, node, 0));

    case IMPORT_BINARY_OP:
	if (n->token == LOTUS_FUNCTION_AND || n->token == LOTUS_FUNCTION_OR) {
	    if (ImportStosb(f, PARSER_TOKEN_FUNCTION) ||
		ImportStosw(f, n->token == LOTUS_FUNCTION_AND ?
				FUNCTION_ID_AND : FUNCTION_ID_OR) ||
		ImportFormulaTraverseTree(f, ImportGetChild(f, node, 0)) ||
		ImportStosb(f, PARSER_TOKEN_ARG_END) ||
		ImportFormulaTraverseTree(f, ImportGetChild(f, node, 1)) ||
		ImportStosb(f, PARSER_TOKEN_ARG_END) ||
		ImportStosb(f, PARSER_TOKEN_CLOSE_FUNCTION))
		return TRUE;
	    return FALSE;
	}
	if (ImportFormulaTraverseTree(f, ImportGetChild(f, node, 0)) ||
	    ImportStosb(f, PARSER_TOKEN_OPERATOR) ||
	    ImportStosb(f, GeoCalcBinaryOpEquiv[n->token -
						LOTUS_FUNCTION_PLUS]))
	    return TRUE;
	return ImportFormulaTraverseTree(f, ImportGetChild(f, node, 1));

    case IMPORT_PARENTHESES:
	if (ImportStosb(f, PARSER_TOKEN_OPEN_PAREN) ||
	    ImportFormulaTraverseTree(f, ImportGetChild(f, node, 0)))
	    return TRUE;
	return ImportStosb(f, PARSER_TOKEN_CLOSE_PAREN);

    case IMPORT_FUNCTION:
	if (ImportTranslateFunction(f, node))
	    return TRUE;
	for (i = 0; i < n->numChildren; i++) {
	    if (ImportFormulaTraverseTree(f, ImportGetChild(f, node, i)) ||
		ImportStosb(f, PARSER_TOKEN_ARG_END))
		return TRUE;
	}
	return ImportStosb(f, PARSER_TOKEN_CLOSE_FUNCTION);

    default:					/* the end of the expression */
	if (ImportFormulaTraverseTree(f, ImportGetChild(f, node, 0)))
	    return TRUE;
	return ImportStosb(f, PARSER_TOKEN_END_OF_EXPRESSION);
    }
}
