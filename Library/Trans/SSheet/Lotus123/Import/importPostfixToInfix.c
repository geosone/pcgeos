/*
 * importPostfixToInfix.c -- after importPostfixToInfix.asm: the
 * conversion of the formula of a Lotus cell, which is stored in postfix
 * (postorder), into GeoCalc's tokens, which are infix.  It is done in two
 * steps, as the asm's: ImportFormulaBuildTree reads the tokens of Lotus
 * and builds the tree of the expression (the operands are leaves, an
 * operator has its operands as children, a function its arguments, the
 * parentheses their expression), ImportFormulaTraverseTree
 * (importTraverseTree.c) walks the tree and writes the tokens.  The nodes
 * have the child and the sibling as indexes into the node array (the
 * asm's offsets); a new child is put in front of the others, so the
 * children come in the order of the arguments.
 *
 * What the asm left to chance and the port decides:
 *   - a token 7 (illegal) and the tokens 0x18 to 0x1e and above 0x79 that
 *     are not the add-in functions are TE_IMPORT_ERROR (the asm
 *     rejected the ones of a range and went through the tables with the
 *     others);
 *   - the add-in functions of 1-2-3 (0x9c, 0xce, 0xff) are functions with a
 *     count of arguments after the token, as CHOOSE, and are the error
 *     function in the cell (the asm took the entry of the tables behind
 *     its end);
 *   - an operator with fewer operands than it needs (a stack that is
 *     empty), a formula that is not ended by the end token inside the
 *     record, a formula of more than 255 tokens are TE_IMPORT_ERROR.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include "lotus123Constant.h"

#define MULT	0xff		/* LOTUS_MULT_ARG_FUNCTION: a count follows */

/* BuildTreeClassificationLookup: the type of the tokens 0 to 0x17 */
static const byte BuildTreeClassification[LOTUS_FUNCTION_UPLUS + 1] = {
    IMPORT_OPERAND,		/* LOTUS_FUNCTION_CONSTANT	0h */
    IMPORT_OPERAND,		/* LOTUS_FUNCTION_VARIABLE	1h */
    IMPORT_OPERAND,		/* LOTUS_FUNCTION_RANGE		2h */
    IMPORT_END_OF_EXPR,		/* LOTUS_FUNCTION_RETURN	3h */
    IMPORT_PARENTHESES,		/* LOTUS_FUNCTION_PARENTHESES	4h */
    IMPORT_OPERAND,		/* LOTUS_FUNCTION_2BYTE_INT	5h */
    IMPORT_OPERAND,		/* LOTUS_FUNCTION_STR_CONST	6h */
    0xff,			/*				7h */
    IMPORT_UNARY_OP,		/* LOTUS_FUNCTION_UMINUS	8h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_PLUS		9h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_SUB		0ah */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_MULTIPLY	0bh */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_DIVIDE	0ch */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_EXPONENT	0dh */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_EQUAL		0eh */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_NOT_EQUAL	0fh */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_LT_OR_EQUAL	10h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_GT_OR_EQUAL	11h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_LT		12h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_GT		13h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_AND		14h */
    IMPORT_BINARY_OP,		/* LOTUS_FUNCTION_OR		15h */
    IMPORT_UNARY_OP,		/* LOTUS_FUNCTION_NOT		16h */
    IMPORT_UNARY_OP		/* LOTUS_FUNCTION_UPLUS		17h */
};

/* ImportLotusTokenDataSizeLookup: the bytes of data after the token
 * (-2: a string with a null, -1: illegal) */
static const sbyte ImportLotusTokenDataSize[LOTUS_FUNCTION_UPLUS + 1] = {
    8,				/* constant		0 */
    4,				/* variable */
    8,				/* range */
    0,				/* return */
    0,				/* parentheses */
    2,				/* 2 byte int		5 */
    -2,				/* string constant */
    -1,				/* illegal */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

/* BuildTreeFixedArgFunctionNumArgsLookupTable: the tokens 0x1f to 0x79 */
static const byte BuildTreeFixedArgs[LOTUS_FUNCTION_DDB -
				     LOTUS_FUNCTION_NA + 1] = {
    0,	/* LOTUS_FUNCTION_NA		1fh */
    0,	/* LOTUS_FUNCTION_ERR		20h */
    1,	/* LOTUS_FUNCTION_ABS		21h */
    1,	/* LOTUS_FUNCTION_INT		22h */
    1,	/* LOTUS_FUNCTION_SQRT		23h */
    1,	/* LOTUS_FUNCTION_LOG		24h */
    1,	/* LOTUS_FUNCTION_LN		25h */
    0,	/* LOTUS_FUNCTION_PI		26h */
    1,	/* LOTUS_FUNCTION_SIN		27h */
    1,	/* LOTUS_FUNCTION_COS		28h */
    1,	/* LOTUS_FUNCTION_TAN		29h */
    2,	/* LOTUS_FUNCTION_ATAN2		2ah */
    1,	/* LOTUS_FUNCTION_ATAN		2bh */
    1,	/* LOTUS_FUNCTION_ASIN		2ch */
    1,	/* LOTUS_FUNCTION_ACOS		2dh */
    1,	/* LOTUS_FUNCTION_EXP		2eh */
    2,	/* LOTUS_FUNCTION_MOD		2fh */
    MULT,	/* LOTUS_FUNCTION_CHOOSE		30h */
    1,	/* LOTUS_FUNCTION_ISNA		31h */
    1,	/* LOTUS_FUNCTION_ISERR		32h */
    0,	/* LOTUS_FUNCTION_FALSE		33h */
    0,	/* LOTUS_FUNCTION_TRUE		34h */
    0,	/* LOTUS_FUNCTION_RAND		35h */
    3,	/* LOTUS_FUNCTION_DATE		36h */
    0,	/* LOTUS_FUNCTION_TODAY		37h */
    3,	/* LOTUS_FUNCTION_PMT		38h */
    3,	/* LOTUS_FUNCTION_PV		39h */
    3,	/* LOTUS_FUNCTION_FV		3ah */
    3,	/* LOTUS_FUNCTION_IF		3bh */
    1,	/* LOTUS_FUNCTION_DAY		3ch */
    1,	/* LOTUS_FUNCTION_MONTH		3dh */
    1,	/* LOTUS_FUNCTION_YEAR		3eh */
    2,	/* LOTUS_FUNCTION_ROUND		3fh */
    3,	/* LOTUS_FUNCTION_TIME		40h */
    1,	/* LOTUS_FUNCTION_HOUR		41h */
    1,	/* LOTUS_FUNCTION_MINUTE		42h */
    1,	/* LOTUS_FUNCTION_SECOND		43h */
    1,	/* LOTUS_FUNCTION_ISNUMBER	44h */
    1,	/* LOTUS_FUNCTION_ISSTRING	45h */
    1,	/* LOTUS_FUNCTION_LENGTH		46h */
    1,	/* LOTUS_FUNCTION_VALUE		47h */
    2,	/* LOTUS_FUNCTION_STRING		48h */
    3,	/* LOTUS_FUNCTION_MID		49h */
    1,	/* LOTUS_FUNCTION_CHR		4ah */
    1,	/* LOTUS_FUNCTION_ASCII		4bh */
    3,	/* LOTUS_FUNCTION_FIND		4ch */
    1,	/* LOTUS_FUNCTION_DATEVALUE	4dh */
    1,	/* LOTUS_FUNCTION_TIMEVALUE	4eh */
    1,	/* LOTUS_FUNCTION_CELLPOINTER	4fh */
    MULT,	/* LOTUS_FUNCTION_SUM		50h */
    MULT,	/* LOTUS_FUNCTION_AVG		51h */
    MULT,	/* LOTUS_FUNCTION_CNT		52h */
    MULT,	/* LOTUS_FUNCTION_MIN		53h */
    MULT,	/* LOTUS_FUNCTION_MAX		54h */
    3,	/* LOTUS_FUNCTION_VLOOKUP	55h */
    2,	/* LOTUS_FUNCTION_NPV		56h */
    MULT,	/* LOTUS_FUNCTION_VAR		57h */
    MULT,	/* LOTUS_FUNCTION_STD		58h */
    2,	/* LOTUS_FUNCTION_IRR		59h */
    3,	/* LOTUS_FUNCTION_HLOOKUP	5ah */
    3,	/* LOTUS_FUNCTION_DSUM		5bh	; dbase */
    3,	/* LOTUS_FUNCTION_DAVG		5ch	; dbase */
    3,	/* LOTUS_FUNCTION_DCNT		5dh	; dbase */
    3,	/* LOTUS_FUNCTION_DMIN		5eh	; dbase */
    3,	/* LOTUS_FUNCTION_DMAX		5fh	; dbase */
    3,	/* LOTUS_FUNCTION_DVAR		60h	; dbase */
    3,	/* LOTUS_FUNCTION_DSTD		61h	; dbase */
    3,	/* LOTUS_FUNCTION_INDEX		62h */
    1,	/* LOTUS_FUNCTION_COLS		63h */
    1,	/* LOTUS_FUNCTION_ROWS		64h */
    2,	/* LOTUS_FUNCTION_REPEAT		65h */
    1,	/* LOTUS_FUNCTION_UPPER		66h */
    1,	/* LOTUS_FUNCTION_LOWER		67h */
    2,	/* LOTUS_FUNCTION_LEFT		68h */
    2,	/* LOTUS_FUNCTION_RIGHT		69h */
    4,	/* LOTUS_FUNCTION_REPLACE	6ah */
    1,	/* LOTUS_FUNCTION_PROPER		6bh */
    2,	/* LOTUS_FUNCTION_CELL		6ch */
    1,	/* LOTUS_FUNCTION_TRIM		6dh */
    1,	/* LOTUS_FUNCTION_CLEAN		6eh */
    1,	/* LOTUS_FUNCTION_S		6fh */
    1,	/* LOTUS_FUNCTION_N		70h */
    2,	/* LOTUS_FUNCTION_EXACT		71h */
    MULT,	/* LOTUS_FUNCTION_CALL		72h */
    1,	/* LOTUS_FUNCTION_APP		73h Sym 1.0 */
    3,	/* LOTUS_FUNCTION_RATE		74h */
    3,	/* LOTUS_FUNCTION_TERM		75h */
    3,	/* LOTUS_FUNCTION_CTERM		76h */
    3,	/* LOTUS_FUNCTION_SLN		77h */
    4,	/* LOTUS_FUNCTION_SOY		78h */
    4,	/* LOTUS_FUNCTION_DDB		79h */
};

/***********************************************************************
 *		The node array and the node stack
 ***********************************************************************/
static TransError
ImportFormulaPushNode(LotusImport *f, word node)
{
    if (f->nodeStackTop >= IMPORT_FORMULA_MAX_TOKENS)
	return TE_IMPORT_ERROR;
    f->nodeStack[f->nodeStackTop++] = node;
    return TE_NO_ERROR;
}

static TransError
ImportFormulaPopNode(LotusImport *f, word *node)
{
    if (!f->nodeStackTop)
	return TE_IMPORT_ERROR;			/* the asm underflowed */
    *node = f->nodeStack[--f->nodeStackTop];
    return TE_NO_ERROR;
}

/* ImportFormulaAddChild: the child in front of the others */
static void
ImportFormulaAddChild(LotusImport *f, word parent, word child)
{
    ImportFormulaNode *p = &f->nodes[parent];

    p->numChildren++;
    f->nodes[child].siblingOffset = p->childOffset;
    p->childOffset = child;
}

/***********************************************************************
 *		ImportFormulaGetToken
 ***********************************************************************
 * SYNOPSIS:	Read the next token of the Lotus stream, make a node for
 *		it and skip its data
 * RETURN:	TE_NO_ERROR with *node the index of the node, or
 *		TE_IMPORT_ERROR (an illegal token, too many tokens, the
 *		end of the record)
 ***********************************************************************/
static TransError
ImportFormulaGetToken(LotusImport *f, word *node)
{
    ImportFormulaNode *n;
    byte token;
    sword size;

    if (f->streamPos >= f->streamSize ||
	f->nodeCount + 1 >= IMPORT_FORMULA_MAX_NODES)
	return TE_IMPORT_ERROR;
    *node = f->nodeCount;
    n = &f->nodes[f->nodeCount++];
    n->tokenOffset = f->streamPos;
    token = n->token = f->stream[f->streamPos++];
    n->numChildren = 0;
    n->childOffset = NULL_NODE;
    n->siblingOffset = NULL_NODE;
    if (token <= LOTUS_FUNCTION_UPLUS) {
	n->tokenType = BuildTreeClassification[token];
	size = ImportLotusTokenDataSize[token];
	if (size == -1)
	    return TE_IMPORT_ERROR;
	if (size == -2) {			/* a string with its null */
	    while (f->streamPos < f->streamSize &&
		   f->stream[f->streamPos])
		f->streamPos++;
	    if (f->streamPos >= f->streamSize)
		return TE_IMPORT_ERROR;
	    f->streamPos++;
	    return TE_NO_ERROR;
	}
    } else {
	if (token != LOTUS_FUNCTION_AAF_START &&
	    token != LOTUS_FUNCTION_AAF_UNKNOWN &&
	    token != LOTUS_FUNCTION_AAF_END &&
	    (token < LOTUS_FUNCTION_NA || token > LOTUS_FUNCTION_DDB))
	    return TE_IMPORT_ERROR;
	n->tokenType = IMPORT_FUNCTION;
	size = 0;
    }
    if (f->streamPos + size > f->streamSize)
	return TE_IMPORT_ERROR;
    f->streamPos += size;
    return TE_NO_ERROR;
}

/* ImportBuildTreeProcessFunctionAddChildren: pop the arguments */
static TransError
ImportBuildTreeProcessFunction(LotusImport *f, word node, word numArgs)
{
    TransError err;

    while (numArgs--) {
	word child;

	if ((err = ImportFormulaPopNode(f, &child)) != TE_NO_ERROR)
	    return err;
	ImportFormulaAddChild(f, node, child);
    }
    return ImportFormulaPushNode(f, node);
}

/***********************************************************************
 *		ImportFormulaBuildTree
 ***********************************************************************
 * SYNOPSIS:	Read the tokens until the end of the formula and build
 *		the tree: an operand is pushed, an operator pops its
 *		operands as its children and is pushed, a function pops
 *		its arguments (the count is in the table, or after the
 *		token of a function with any number of them), the end
 *		pops the expression, which is the root
 ***********************************************************************/
static TransError
ImportFormulaBuildTree(LotusImport *f)
{
    for (;;) {
	word node, child;
	ImportFormulaNode *n;
	TransError err;

	if ((err = ImportFormulaGetToken(f, &node)) != TE_NO_ERROR)
	    return err;
	n = &f->nodes[node];
	switch (n->tokenType) {
	case IMPORT_FUNCTION: {
	    word numArgs;

	    if (n->token >= LOTUS_FUNCTION_NA &&
		n->token <= LOTUS_FUNCTION_DDB)
		numArgs = BuildTreeFixedArgs[n->token - LOTUS_FUNCTION_NA];
	    else
		numArgs = MULT;
	    if (numArgs == MULT) {
		if (f->streamPos >= f->streamSize)
		    return TE_IMPORT_ERROR;
		numArgs = f->stream[f->streamPos++];
	    }
	    err = ImportBuildTreeProcessFunction(f, node, numArgs);
	    break;
	}
	case IMPORT_OPERAND:
	    err = ImportFormulaPushNode(f, node);
	    break;
	case IMPORT_UNARY_OP:
	case IMPORT_PARENTHESES:
	    err = ImportBuildTreeProcessFunction(f, node, 1);
	    break;
	case IMPORT_BINARY_OP:
	    err = ImportBuildTreeProcessFunction(f, node, 2);
	    break;
	default:				/* IMPORT_END_OF_EXPR */
	    if ((err = ImportFormulaPopNode(f, &child)) == TE_NO_ERROR) {
		ImportFormulaAddChild(f, node, child);
		f->root = child;
		return TE_NO_ERROR;
	    }
	    break;
	}
	if (err != TE_NO_ERROR)
	    return err;
    }
}

/***********************************************************************
 *		ImportFormulaLotusPostfixToCalcInfix
 ***********************************************************************
 * SYNOPSIS:	Convert the formula of the record to GeoCalc's tokens
 *		in f->out at f->outPos (the end of expression token is
 *		not stored)
 * PASS:	data, size the tokens of the formula and what is left of
 *		the record
 * RETURN:	TE_NO_ERROR (also if the output overflowed: it is the
 *		error function then), TE_OUT_OF_MEMORY, TE_IMPORT_ERROR
 ***********************************************************************/
TransError
ImportFormulaLotusPostfixToCalcInfix(LotusImport *f, const byte *data,
				     word size)
{
    TransError err;

    f->stream = data;
    f->streamSize = size;
    f->streamPos = 0;
    f->nodeCount = 0;
    f->nodeStackTop = 0;
    f->nodes = calloc(IMPORT_FORMULA_MAX_NODES, sizeof(ImportFormulaNode));
    if (!f->nodes)
	return TE_OUT_OF_MEMORY;
    err = ImportFormulaBuildTree(f);
    if (err == TE_NO_ERROR)
	(void) ImportFormulaTraverseTree(f, f->root);
    free(f->nodes);
    f->nodes = NULL;
    return err;
}
