/*
 * exportInfixToPostfix.c -- after exportInfixToPostfix.asm: the conversion
 * of the formula of a GeoCalc cell, which is a stream of tokens in infix
 * order, to Lotus' postfix formula.  The algorithm is the one of Kruse's
 * "Data Structures & Program Design" (pages 328 to 333): the operands are
 * written as they come, the operators wait on a stack (a byte for an
 * operator, the open parenthesis with the high bit set) until one of a
 * lower priority comes, the functions (arguments between FUNCTION and
 * CLOSE_FUNCTION, with ARG_END after each) write their code and, for the
 * ones that need it, the number of the arguments after their arguments.
 * AND and OR, which are operators in Lotus, are written as the code N-1
 * times after the N arguments.
 *
 * The operator stack is the pair of opTop (the entries of the stack) and
 * opCount (the operators of the function being converted: a function
 * starts a new count, and restores the old at its end), as the asm's
 * ESF_operatorStackTopOffset and ESF_operatorCount.
 *
 * A formula that cannot be converted (an operator Lotus does not have: %,
 * modulo, &, the intersection of ranges; a function it does not have; a
 * range as an argument of AND or OR; too long for the record; too few
 * arguments to AND or OR; the stream ends too soon) is the function ERR:
 * the output is that code and the end of the formula.
 *
 * Kept as the asm has it: the function processing returns the code of the
 * function, or the number of the arguments for the functions that have
 * it after their code (@SUM, @AVG, @COUNT, @MIN, @MAX, @STD, @VAR,
 * @CHOOSE), and the loop ends when it is the number of the end of the
 * expression token (3): a call of one of those functions with three
 * arguments ends the conversion (the rest of the formula, if there is any,
 * is not written).  The asm tested an operator against the priority of the
 * operator on the stack that is the one of the instack table also for the
 * new operator.
 */
#include <geos.h>
#include <string.h>
#include <math.h>
#include "lotus123Constant.h"

#define NOLOTUS		0xff		/* a function Lotus has not */
#define PAREN_ENTRY	(0x80 | PARSER_TOKEN_OPEN_PAREN)
#define NUMBER_OF_OPERATOR_TYPES	15

/* LotusFunctionEquivTable: the code of Lotus for the GeoCalc functions
 * (by FunctionID >> 1; 0 and NOLOTUS: there is none) */
static const byte LotusFunctionEquiv[] = {
    [FUNCTION_ID_ABS >> 1] = LOTUS_FUNCTION_ABS,
    [FUNCTION_ID_ACOS >> 1] = LOTUS_FUNCTION_ACOS,
    [FUNCTION_ID_ACOSH >> 1] = NOLOTUS,
    [FUNCTION_ID_AND >> 1] = LOTUS_FUNCTION_AND,
    [FUNCTION_ID_ASIN >> 1] = LOTUS_FUNCTION_ASIN,
    [FUNCTION_ID_ASINH >> 1] = NOLOTUS,
    [FUNCTION_ID_ATAN >> 1] = LOTUS_FUNCTION_ATAN,
    [FUNCTION_ID_ATAN2 >> 1] = LOTUS_FUNCTION_ATAN2,
    [FUNCTION_ID_ATANH >> 1] = NOLOTUS,
    [FUNCTION_ID_AVG >> 1] = LOTUS_FUNCTION_AVG,
    [FUNCTION_ID_CHAR >> 1] = LOTUS_FUNCTION_CHR,
    [FUNCTION_ID_CHOOSE >> 1] = LOTUS_FUNCTION_CHOOSE,
    [FUNCTION_ID_CLEAN >> 1] = LOTUS_FUNCTION_CLEAN,
    [FUNCTION_ID_CODE >> 1] = LOTUS_FUNCTION_ASCII,
    [FUNCTION_ID_COLS >> 1] = LOTUS_FUNCTION_COLS,
    [FUNCTION_ID_COS >> 1] = LOTUS_FUNCTION_COS,
    [FUNCTION_ID_COSH >> 1] = NOLOTUS,
    [FUNCTION_ID_COUNT >> 1] = LOTUS_FUNCTION_CNT,
    [FUNCTION_ID_CTERM >> 1] = LOTUS_FUNCTION_CTERM,
    [FUNCTION_ID_DATE >> 1] = LOTUS_FUNCTION_DATE,
    [FUNCTION_ID_DATEVALUE >> 1] = LOTUS_FUNCTION_DATEVALUE,
    [FUNCTION_ID_DAY >> 1] = LOTUS_FUNCTION_DAY,
    [FUNCTION_ID_DDB >> 1] = LOTUS_FUNCTION_DDB,
    [FUNCTION_ID_ERR >> 1] = LOTUS_FUNCTION_ERR,
    [FUNCTION_ID_EXACT >> 1] = LOTUS_FUNCTION_EXACT,
    [FUNCTION_ID_EXP >> 1] = LOTUS_FUNCTION_EXP,
    [FUNCTION_ID_FACT >> 1] = NOLOTUS,
    [FUNCTION_ID_FALSE >> 1] = LOTUS_FUNCTION_FALSE,
    [FUNCTION_ID_FIND >> 1] = LOTUS_FUNCTION_FIND,
    [FUNCTION_ID_FV >> 1] = LOTUS_FUNCTION_FV,
    [FUNCTION_ID_HLOOKUP >> 1] = LOTUS_FUNCTION_HLOOKUP,
    [FUNCTION_ID_HOUR >> 1] = LOTUS_FUNCTION_HOUR,
    [FUNCTION_ID_IF >> 1] = LOTUS_FUNCTION_IF,
    [FUNCTION_ID_INDEX >> 1] = LOTUS_FUNCTION_INDEX,
    [FUNCTION_ID_INT >> 1] = LOTUS_FUNCTION_INT,
    [FUNCTION_ID_IRR >> 1] = LOTUS_FUNCTION_IRR,
    [FUNCTION_ID_ISERR >> 1] = LOTUS_FUNCTION_ISERR,
    [FUNCTION_ID_ISNUMBER >> 1] = LOTUS_FUNCTION_ISNUMBER,
    [FUNCTION_ID_ISSTRING >> 1] = LOTUS_FUNCTION_ISSTRING,
    [FUNCTION_ID_LEFT >> 1] = LOTUS_FUNCTION_LEFT,
    [FUNCTION_ID_LENGTH >> 1] = LOTUS_FUNCTION_LENGTH,
    [FUNCTION_ID_LN >> 1] = LOTUS_FUNCTION_LN,
    [FUNCTION_ID_LOG >> 1] = LOTUS_FUNCTION_LOG,
    [FUNCTION_ID_LOWER >> 1] = LOTUS_FUNCTION_LOWER,
    [FUNCTION_ID_MAX >> 1] = LOTUS_FUNCTION_MAX,
    [FUNCTION_ID_MID >> 1] = LOTUS_FUNCTION_MID,
    [FUNCTION_ID_MIN >> 1] = LOTUS_FUNCTION_MIN,
    [FUNCTION_ID_MINUTE >> 1] = LOTUS_FUNCTION_MINUTE,
    [FUNCTION_ID_MOD >> 1] = LOTUS_FUNCTION_MOD,
    [FUNCTION_ID_MONTH >> 1] = LOTUS_FUNCTION_MONTH,
    [FUNCTION_ID_N >> 1] = LOTUS_FUNCTION_N,
    [FUNCTION_ID_NA >> 1] = LOTUS_FUNCTION_NA,
    [FUNCTION_ID_NOW >> 1] = LOTUS_FUNCTION_TODAY,
    [FUNCTION_ID_NPV >> 1] = LOTUS_FUNCTION_NPV,
    [FUNCTION_ID_OR >> 1] = LOTUS_FUNCTION_OR,
    [FUNCTION_ID_PI >> 1] = LOTUS_FUNCTION_PI,
    [FUNCTION_ID_PMT >> 1] = LOTUS_FUNCTION_PMT,
    [FUNCTION_ID_PRODUCT >> 1] = NOLOTUS,
    [FUNCTION_ID_PROPER >> 1] = LOTUS_FUNCTION_PROPER,
    [FUNCTION_ID_PV >> 1] = LOTUS_FUNCTION_PV,
    [FUNCTION_ID_RANDOM_N >> 1] = NOLOTUS,
    [FUNCTION_ID_RANDOM >> 1] = LOTUS_FUNCTION_RAND,
    [FUNCTION_ID_RATE >> 1] = LOTUS_FUNCTION_RATE,
    [FUNCTION_ID_REPEAT >> 1] = LOTUS_FUNCTION_REPEAT,
    [FUNCTION_ID_REPLACE >> 1] = LOTUS_FUNCTION_REPLACE,
    [FUNCTION_ID_RIGHT >> 1] = LOTUS_FUNCTION_RIGHT,
    [FUNCTION_ID_ROUND >> 1] = LOTUS_FUNCTION_ROUND,
    [FUNCTION_ID_ROWS >> 1] = LOTUS_FUNCTION_ROWS,
    [FUNCTION_ID_SECOND >> 1] = LOTUS_FUNCTION_SECOND,
    [FUNCTION_ID_SIN >> 1] = LOTUS_FUNCTION_SIN,
    [FUNCTION_ID_SINH >> 1] = NOLOTUS,
    [FUNCTION_ID_SLN >> 1] = LOTUS_FUNCTION_SLN,
    [FUNCTION_ID_SQRT >> 1] = LOTUS_FUNCTION_SQRT,
    [FUNCTION_ID_STD >> 1] = LOTUS_FUNCTION_STD,
    [FUNCTION_ID_STDP >> 1] = NOLOTUS,
    [FUNCTION_ID_STRING >> 1] = LOTUS_FUNCTION_STRING,
    [FUNCTION_ID_SUM >> 1] = LOTUS_FUNCTION_SUM,
    [FUNCTION_ID_SYD >> 1] = LOTUS_FUNCTION_SOY,
    [FUNCTION_ID_TAN >> 1] = LOTUS_FUNCTION_TAN,
    [FUNCTION_ID_TANH >> 1] = NOLOTUS,
    [FUNCTION_ID_TERM >> 1] = LOTUS_FUNCTION_TERM,
    [FUNCTION_ID_TIME >> 1] = LOTUS_FUNCTION_TIME,
    [FUNCTION_ID_TIMEVALUE >> 1] = LOTUS_FUNCTION_TIMEVALUE,
    [FUNCTION_ID_TODAY >> 1] = LOTUS_FUNCTION_TODAY,
    [FUNCTION_ID_TRIM >> 1] = LOTUS_FUNCTION_TRIM,
    [FUNCTION_ID_TRUE >> 1] = LOTUS_FUNCTION_TRUE,
    [FUNCTION_ID_TRUNC >> 1] = NOLOTUS,
    [FUNCTION_ID_UPPER >> 1] = LOTUS_FUNCTION_UPPER,
    [FUNCTION_ID_VALUE >> 1] = LOTUS_FUNCTION_VALUE,
    [FUNCTION_ID_VAR >> 1] = LOTUS_FUNCTION_VAR,
    [FUNCTION_ID_VARP >> 1] = NOLOTUS,
    [FUNCTION_ID_VLOOKUP >> 1] = LOTUS_FUNCTION_VLOOKUP,
    [FUNCTION_ID_WEEKDAY >> 1] = NOLOTUS,
    [FUNCTION_ID_YEAR >> 1] = LOTUS_FUNCTION_YEAR,
    [FUNCTION_ID_FILENAME >> 1] = NOLOTUS,
    [FUNCTION_ID_PAGE >> 1] = NOLOTUS,
    [FUNCTION_ID_PAGES >> 1] = NOLOTUS,
};

/* LotusNumArgsRequiredTable: the functions with the number of their
 * arguments after the code */
static const byte LotusNumArgsRequired[sizeof(LotusFunctionEquiv)] = {
    [FUNCTION_ID_AVG >> 1] = 1,
    [FUNCTION_ID_CHOOSE >> 1] = 1,
    [FUNCTION_ID_COUNT >> 1] = 1,
    [FUNCTION_ID_MAX >> 1] = 1,
    [FUNCTION_ID_MIN >> 1] = 1,
    [FUNCTION_ID_STD >> 1] = 1,
    [FUNCTION_ID_SUM >> 1] = 1,
    [FUNCTION_ID_VAR >> 1] = 1,
};

/* LotusOperatorEquivTable: by OperatorType */
static const byte LotusOperatorEquiv[] = {
    NOLOTUS,				/* OP_RANGE_SEPARATOR */
    LOTUS_FUNCTION_UMINUS,		/* OP_NEGATION */
    NOLOTUS,				/* OP_PERCENT */
    LOTUS_FUNCTION_EXPONENT,
    LOTUS_FUNCTION_MULTIPLY,
    LOTUS_FUNCTION_DIVIDE,
    NOLOTUS,				/* OP_MODULO */
    LOTUS_FUNCTION_PLUS,
    LOTUS_FUNCTION_SUB,
    LOTUS_FUNCTION_EQUAL,
    LOTUS_FUNCTION_NOT_EQUAL,
    LOTUS_FUNCTION_LT,
    LOTUS_FUNCTION_GT,
    LOTUS_FUNCTION_LT_OR_EQUAL,
    LOTUS_FUNCTION_GT_OR_EQUAL,
    NOLOTUS,				/* OP_STRING_CONCAT */
    NOLOTUS				/* OP_RANGE_INTERSECTION */
};

/* InstackPriorityLookup: by OperatorType */
static const byte InstackPriority[NUMBER_OF_OPERATOR_TYPES] = {
    0xff,	/* separator */
    7,		/* negation */
    0xff,	/* percent */
    7,		/* exponentiation */
    6,		/* multiplication */
    6,		/* division */
    6,		/* modulo */
    5,		/* addition */
    5,		/* subtraction */
    4,		/* = */
    4,		/* <> */
    4,		/* < */
    4,		/* > */
    4,		/* <= */
    4		/* >= */
};

/* the state of a conversion: the stream of tokens and the output (the
 * data of the record from pos on) */
typedef struct {
    LotusExport	*f;
    const byte	*p, *end;
    word	pos;
} Conv;

#define OUT(c)		(ESF_DATA((c)->f))

/* CheckSize: TRUE if size more bytes do not fit the buffer */
static Boolean
Overflow(const Conv *c, word size)
{
    return (word) (c->pos + size) >= EXPORT_STACK_FRAME_BUF_SIZE - 1;
}

/* the data of a token is in the stream */
static Boolean
Need(const Conv *c, word n)
{
    return (word) (c->end - c->p) >= n;
}

static void
PushOperator(LotusExport *f, byte op)
{
    f->opStack[f->opTop++] = op;
    f->opCount++;
}

static byte
PopOperator(LotusExport *f)
{
    f->opCount--;
    return f->opStack[--f->opTop];
}

/* ExportFormulaPutOperator: TRUE if Lotus has no code for it or the
 * output is full */
static Boolean
PutOperator(Conv *c, byte op)
{
    byte code;

    if (op & 0x80) {
	code = LOTUS_FUNCTION_PARENTHESES;
    } else {
	if (op >= sizeof(LotusOperatorEquiv))
	    return TRUE;
	code = LotusOperatorEquiv[op];
	if (code == NOLOTUS)
	    return TRUE;
    }
    if (Overflow(c, 1))
	return TRUE;
    OUT(c)[c->pos++] = code;
    return FALSE;
}

/* ProcessCellReference: the row and the column of GeoCalc, the column
 * first, with the absolute bit the other way round and no bit 14 */
static Boolean
ProcessCellReference(Conv *c)
{
    word row, col;

    if (!Need(c, 4) || Overflow(c, 4))
	return TRUE;
    row = (word) (c->p[0] | (c->p[1] << 8));
    col = (word) (c->p[2] | (c->p[3] << 8));
    col = (word) ((col ^ 0x8000) & ~0x4000);
    row = (word) ((row ^ 0x8000) & ~0x4000);
    OUT(c)[c->pos++] = (byte) col;
    OUT(c)[c->pos++] = (byte) (col >> 8);
    OUT(c)[c->pos++] = (byte) row;
    OUT(c)[c->pos++] = (byte) (row >> 8);
    c->p += 4;
    return FALSE;
}

/* the processing of the tokens: TRUE on an error, *al what the asm's
 * routines return in al */
static Boolean
ProcessNumber(Conv *c, byte *al)
{
    FloatNum n;
    double d;

    *al = 0;
    if (!Need(c, FPSIZE) || Overflow(c, FPSIZE_IEEE64 + 1))
	return TRUE;
    OUT(c)[c->pos++] = LOTUS_FUNCTION_CONSTANT;
    memcpy(&n, c->p, FPSIZE);
    FloatPushNumber(&n);
    FloatGeos80ToIEEE64(&d);
    memcpy(OUT(c) + c->pos, &d, FPSIZE_IEEE64);
    c->p += FPSIZE;
    c->pos += FPSIZE_IEEE64;
    return FALSE;
}

static Boolean
ProcessString(Conv *c, byte *al)
{
    word len;

    *al = 0;
    if (!Need(c, 2))
	return TRUE;
    len = (word) (c->p[0] | (c->p[1] << 8));
    c->p += 2;
    if (!Need(c, len) || Overflow(c, (word) (len + 2)))
	return TRUE;
    OUT(c)[c->pos++] = LOTUS_FUNCTION_STR_CONST;
    memcpy(OUT(c) + c->pos, c->p, len);
    c->p += len;
    c->pos += len;
    OUT(c)[c->pos++] = 0;
    return FALSE;
}

static Boolean
ProcessCell(Conv *c, byte *al)
{
    *al = 0;
    if (Overflow(c, 5))
	return TRUE;
    OUT(c)[c->pos++] = LOTUS_FUNCTION_VARIABLE;
    return ProcessCellReference(c);
}

/* names: Lotus uses the range of the name, which the converter cannot
 * get: the text #NAME# */
static Boolean
ProcessName(Conv *c, byte *al)
{
    *al = 0;
    if (!Need(c, 2))
	return TRUE;
    c->p += 2;
    if (Overflow(c, 8))
	return TRUE;
    OUT(c)[c->pos++] = LOTUS_FUNCTION_STR_CONST;
    memcpy(OUT(c) + c->pos, "#NAME#", 7);
    c->pos += 7;
    return FALSE;
}

static Boolean
ProcessEndOfExpr(Conv *c, byte *al)
{
    while (c->f->opCount) {
	if (PutOperator(c, PopOperator(c->f)))
	    return TRUE;
    }
    *al = PARSER_TOKEN_END_OF_EXPRESSION;
    return FALSE;
}

static Boolean
ProcessLeftParen(Conv *c, byte *al)
{
    if (c->f->opTop >= OPERATOR_STACK_MAX_ENTRIES)
	return TRUE;
    PushOperator(c->f, PAREN_ENTRY);
    *al = PARSER_TOKEN_OPEN_PAREN;
    return FALSE;
}

/* the operators down to the open parenthesis are written, then the
 * parentheses */
static Boolean
ProcessRightParen(Conv *c, byte *al)
{
    byte op;

    *al = 0;
    if (!c->f->opCount)
	return TRUE;
    op = PopOperator(c->f);
    while (op != PAREN_ENTRY) {
	if (PutOperator(c, op) || !c->f->opCount)
	    return TRUE;
	op = PopOperator(c->f);
    }
    return PutOperator(c, op);
}

/* an operator: the ones on the stack of the same or a higher priority
 * are written first (not past a parenthesis); the range separator makes
 * the cell reference before it the first of a range, and adds the second */
static Boolean
ProcessOperator(Conv *c, byte *al)
{
    LotusExport *f = c->f;
    byte op, prio;

    *al = 0;
    if (!Need(c, 1))
	return TRUE;
    op = *c->p++;
    if (op == OP_RANGE_SEPARATOR) {
	if (c->pos < 5 || !Need(c, 1) || *c->p++ != PARSER_TOKEN_CELL)
	    return TRUE;
	OUT(c)[c->pos - 5] = LOTUS_FUNCTION_RANGE;
	return ProcessCellReference(c);
    }
    prio = op < NUMBER_OF_OPERATOR_TYPES ? InstackPriority[op] : 0xff;
    while (f->opCount) {
	byte top = f->opStack[f->opTop - 1], tp;

	if (top & 0x80)
	    break;
	tp = top < NUMBER_OF_OPERATOR_TYPES ? InstackPriority[top] : 0xff;
	if (tp < prio)
	    break;
	(void) PopOperator(f);
	if (PutOperator(c, top))
	    return TRUE;
    }
    if (f->opTop >= OPERATOR_STACK_MAX_ENTRIES)
	return TRUE;
    PushOperator(f, op);
    return FALSE;
}

static Boolean ProcessFunction(Conv *c, byte *al);

/* the processor of a token (the table ParserTokenProcessor) */
static Boolean
ProcessToken(Conv *c, byte tok, byte *al)
{
    switch (tok) {
    case PARSER_TOKEN_NUMBER:		return ProcessNumber(c, al);
    case PARSER_TOKEN_STRING:		return ProcessString(c, al);
    case PARSER_TOKEN_CELL:		return ProcessCell(c, al);
    case PARSER_TOKEN_END_OF_EXPRESSION: return ProcessEndOfExpr(c, al);
    case PARSER_TOKEN_OPEN_PAREN:	return ProcessLeftParen(c, al);
    case PARSER_TOKEN_CLOSE_PAREN:	return ProcessRightParen(c, al);
    case PARSER_TOKEN_NAME:		return ProcessName(c, al);
    case PARSER_TOKEN_FUNCTION:		return ProcessFunction(c, al);
    case PARSER_TOKEN_OPERATOR:		return ProcessOperator(c, al);
    }
    return TRUE;			/* CLOSE_FUNCTION, ARG_END: none */
}

/* ProcessFunctionCleanOperatorStack: the operators the argument left */
static Boolean
CleanOperatorStack(Conv *c, byte count)
{
    while (count) {
	if (!c->f->opCount || PutOperator(c, PopOperator(c->f)))
	    return TRUE;
	count--;
    }
    return FALSE;
}

/***********************************************************************
 *		ProcessFunction
 ***********************************************************************
 * SYNOPSIS:	A function: the arguments up to CLOSE_FUNCTION (each
 *		with its own operators, written at its ARG_END), then
 *		the code of the function, for AND and OR as the
 *		operators N-1 times, for some the number of arguments
 * RETURN:	TRUE on an error
 ***********************************************************************/
static Boolean
ProcessFunction(Conv *c, byte *al)
{
    LotusExport *f = c->f;
    word id, idx, cx;
    byte cl = 0, ch = 0, code;

    if (!Need(c, 2))
	return TRUE;
    id = (word) (c->p[0] | (c->p[1] << 8));
    c->p += 2;
    for (;;) {
	byte tok, old, a;

	if (!Need(c, 1))
	    return TRUE;
	tok = *c->p++;
	if (tok == PARSER_TOKEN_ARG_END) {
	    if (CleanOperatorStack(c, ch))
		return TRUE;
	    cl++;
	    ch = 0;
	    continue;
	}
	if (tok == PARSER_TOKEN_CLOSE_FUNCTION)
	    break;
	if ((id == FUNCTION_ID_AND || id == FUNCTION_ID_OR) &&
	    tok == PARSER_TOKEN_OPERATOR && Need(c, 1) &&
	    *c->p == OP_RANGE_SEPARATOR)
	    return TRUE;		/* a range as the argument */
	if (tok == PARSER_TOKEN_END_OF_EXPRESSION)
	    return TRUE;
	old = f->opCount;
	if (tok == PARSER_TOKEN_FUNCTION)
	    f->opCount = 0;
	if (ProcessToken(c, tok, &a))
	    return TRUE;
	if (tok == PARSER_TOKEN_FUNCTION)
	    f->opCount = old;
	ch = (byte) (ch + (byte) (f->opCount - old));
    }
    idx = (word) (id >> 1);
    if (idx >= sizeof(LotusFunctionEquiv))
	return TRUE;
    code = LotusFunctionEquiv[idx];
    if (code == NOLOTUS || code == 0)
	return TRUE;
    if (code == LOTUS_FUNCTION_AND || code == LOTUS_FUNCTION_OR) {
	cx = (word) (cl | (ch << 8));
	if ((sword) cx < 2)
	    return TRUE;		/* fewer than 2 arguments */
	cx -= 2;
	if (cx) {
	    if (Overflow(c, cx))
		return TRUE;
	    memset(OUT(c) + c->pos, code, cx);
	    c->pos += cx;
	}
    }
    if (Overflow(c, 1))
	return TRUE;
    OUT(c)[c->pos++] = code;
    *al = code;
    if (LotusNumArgsRequired[idx]) {
	if (Overflow(c, 1))
	    return TRUE;
	OUT(c)[c->pos++] = cl;
	*al = cl;
    }
    return FALSE;
}

/***********************************************************************
 *		ExportFormulaCalcInfixToLotusPostfix
 ***********************************************************************
 * SYNOPSIS:	Convert the tokens of the formula to Lotus' postfix
 * PASS:	tokens, size the formula of the cell; pos the offset in
 *		the data of the record to write at
 * RETURN:	the offset after the formula and its end token
 ***********************************************************************/
word
ExportFormulaCalcInfixToLotusPostfix(LotusExport *f, const byte *tokens,
				     word size, word pos)
{
    Conv c;
    byte *out = ESF_DATA(f);

    c.f = f;
    c.p = tokens;
    c.end = tokens + size;
    c.pos = pos;
    f->opTop = 0;
    f->opCount = 0;
    for (;;) {
	byte tok, old, al = 0;

	if (c.p >= c.end)
	    goto overflow;
	tok = *c.p++;
	old = f->opCount;
	if (tok == PARSER_TOKEN_FUNCTION)
	    f->opCount = 0;
	if (ProcessToken(&c, tok, &al))
	    goto overflow;
	if (tok == PARSER_TOKEN_FUNCTION)
	    f->opCount = old;
	if (al == PARSER_TOKEN_END_OF_EXPRESSION)
	    break;
    }
    out[c.pos++] = LOTUS_FUNCTION_RETURN;
    return c.pos;
overflow:
    out[pos] = LOTUS_FUNCTION_ERR;
    out[pos + 1] = LOTUS_FUNCTION_RETURN;
    return (word) (pos + 2);
}
