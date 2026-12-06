/*
 * parseOperators.c -- after parseOperators.asm: the operators, and the
 * routines that check and replace the arguments of operators and
 * functions.  An operator's arguments are the top one or two of the
 * argument stack (the right one on top); its result replaces them.  An
 * error among them becomes the result.
 *
 * The comparisons go by the sign and zero flags the asm compared after
 * lahf: for strings those of the last byte compare of the kernel's
 * string compare (the sign of the difference of the two lexical values
 * as a byte), then of the lengths.
 */
#include "parseInt.h"

void Pop1Arg(EvalParameters *ep)
{
    ParserEvalPopNArgs(ep, 1);
}

/* how many of the top n arguments are numbers */
word GetNumberOfNumericArgs(EvalParameters *ep, word n)
{
    byte *save = ep->EP_argStack;
    word count = 0;

    while (n--) {
	if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	    count++;
	Pop1Arg(ep);
    }
    ep->EP_argStack = save;
    return count;
}

/* replace the top n arguments with the error */
Boolean PropogateError(EvalParameters *ep, byte error, word n)
{
    ParserEvalPopNArgs(ep, n);
    if (ParserEvalPushArgument(ep, ESAT_ERROR, 0))
	return TRUE;
    ASE_ERROR(ep->EP_argStack) = error;
    return FALSE;
}

/*
 * Check the top n (1 or 2) arguments for one of the types: TRUE (done)
 * if one was an error or of another type, which then replaced them.
 * (The asm cleared the carry of PropogateError there.)
 */
Boolean PropogateErrorsCheckArgs(EvalParameters *ep, EvalStackArgumentType types,
				 word n)
{
    byte *top = ep->EP_argStack, *arg = top, error;

    for (;;) {
	if (ASE_TYPE(arg) & ESAT_ERROR) {
	    error = ASE_ERROR(arg);
	    break;
	}
	if (!(ASE_TYPE(arg) & types)) {
	    error = PSEE_WRONG_TYPE;
	    break;
	}
	if (!--n) {
	    ep->EP_argStack = top;
	    return FALSE;
	}
	Pop1Arg(ep);
	arg = ep->EP_argStack;
    }
    (void) PropogateError(ep, error, n);
    return TRUE;
}

/*
 * The end of a float operation on n arguments: its result (an error, or
 * the number left on the float stack) replaces them.
 */
Boolean FinishFloatOp(EvalParameters *ep, word n)
{
    if (ParseFloatError(ep)) {
	FloatDrop();
	return PropogateError(ep, ep->EP_error, n);
    }
    ParserEvalPopNArgs(ep, (word) (n - 1));
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* arithmetic */

static Boolean OpNegation(EvalParameters *ep)
{
    if (PropogateErrorsCheckArgs(ep, ESAT_NUMBER, 1))
	return FALSE;
    FloatNegate();
    return FinishFloatOp(ep, 1);
}

static Boolean OpPercent(EvalParameters *ep)
{
    if (PropogateErrorsCheckArgs(ep, ESAT_NUMBER, 1))
	return FALSE;
    FloatAsciiToFloat(FAF_PUSH_RESULT, 3, "100", NULL);
    FloatDivide();
    return FinishFloatOp(ep, 1);
}

/* a binary float operation */
static Boolean BinaryFloatOp(EvalParameters *ep, void _pascal (*op)(void))
{
    if (PropogateErrorsCheckArgs(ep, ESAT_NUMBER, 2))
	return FALSE;
    op();
    return FinishFloatOp(ep, 2);
}

static Boolean OpExponentiation(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatExponential);
}

static Boolean OpMultiplication(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatMultiply);
}

static Boolean OpDivision(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatDivide);
}

static Boolean OpModulo(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatMod);
}

static Boolean OpAddition(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatAdd);
}

static Boolean OpSubtraction(EvalParameters *ep)
{
    return BinaryFloatOp(ep, FloatSub);
}

/* ------------------------------------------------------------------ */
/* comparisons */

/*
 * The flags of LocalCmpStringsNoCase (DoStringCompare) on n characters
 * (0: to the null).
 */
byte ParseCmpStringsNoCaseFlags(const char *s1, const char *s2, word n)
{
    byte a = 0xff, b = 0xff, d;

    for (;;) {
	if (!(a | b))
	    return CF_ZERO;
	a = (byte) LocalLexicalValueNoCase((byte) *s1++);
	b = (byte) LocalLexicalValueNoCase((byte) *s2++);
	d = (byte) (a - b);
	if (d)
	    return (byte) (d & CF_SIGN);
	if (!--n)
	    return CF_ZERO;
    }
}

/* CompareStringsNoCase: the strings, then their lengths */
static byte CompareStringsNoCase(const char *s1, word len1, const char *s2,
				 word len2)
{
    byte flags = ParseCmpStringsNoCaseFlags(s1, s2,
				       (word) (len1 < len2 ? len1 : len2));
    word d;

    if (!(flags & CF_ZERO))
	return flags;
    d = (word) (len1 - len2);
    return (byte) (!d ? CF_ZERO : (d & 0x8000) ? CF_SIGN : 0);
}

/*
 * The comparison of the top two arguments: TRUE (1) if its flags are
 * flags1, or flags2 (unless 0xff).
 */
static Boolean CompareOperator(EvalParameters *ep, byte flags1, byte flags2)
{
    byte *x2 = ep->EP_argStack, *x1, t1, t2, flags;
    sword r;

    Pop1Arg(ep);
    x1 = ep->EP_argStack;
    t1 = (byte) (ASE_TYPE(x1) & (ESAT_STRING | ESAT_NUMBER));
    t2 = (byte) (ASE_TYPE(x2) & (ESAT_STRING | ESAT_NUMBER));
    if (t1 != t2)
	return PropogateError(ep, PSEE_WRONG_TYPE, 1);
    if (t1 & ESAT_NUMBER) {
	r = FloatCompAndDrop();
	flags = (byte) (r < 0 ? CF_SIGN : !r ? CF_ZERO : 0);
    } else {
	flags = CompareStringsNoCase(ASE_STRING(x1), ASE_STRING_LENGTH(x1),
				     ASE_STRING(x2), ASE_STRING_LENGTH(x2));
    }
    FloatWordToFloat((word) (flags == flags1 ||
			     (flags2 != 0xff && flags == flags2)));
    Pop1Arg(ep);
    return ParserEvalPushArgument(ep, ESAT_NUMBER, 0);
}

static Boolean Compare(EvalParameters *ep, byte flags1, byte flags2)
{
    if (PropogateErrorsCheckArgs(ep, ESAT_NUMBER | ESAT_STRING, 2))
	return FALSE;
    return CompareOperator(ep, flags1, flags2);
}

static Boolean OpEqual(EvalParameters *ep)
{
    return Compare(ep, CF_ZERO, 0xff);
}

static Boolean OpNotEqual(EvalParameters *ep)
{
    return Compare(ep, CF_SIGN, 0);
}

static Boolean OpLessThan(EvalParameters *ep)
{
    return Compare(ep, CF_SIGN, 0xff);
}

static Boolean OpGreaterThan(EvalParameters *ep)
{
    return Compare(ep, 0, 0xff);
}

static Boolean OpLessThanOrEqual(EvalParameters *ep)
{
    return Compare(ep, CF_ZERO, CF_SIGN);
}

static Boolean OpGreaterThanOrEqual(EvalParameters *ep)
{
    return Compare(ep, CF_ZERO, 0);
}

/* ------------------------------------------------------------------ */
/* ranges */

/* first.row <= last.row, first.column <= last.column */
static void OrderRangeCells(byte *data)
{
    word a, b;

    a = ParseGetWord(data);
    b = ParseGetWord(data + 4);
    if (a > b) {
	ParseSetWord(data, b);
	ParseSetWord(data + 4, a);
    }
    a = ParseGetWord(data + 2);
    b = ParseGetWord(data + 6);
    if (a > b) {
	ParseSetWord(data + 2, b);
	ParseSetWord(data + 6, a);
    }
}

/* a:b, the range from the first cell of a to the last of b */
Boolean OpRangeSeparator(EvalParameters *ep)
{
    EvalRangeData r;
    byte *arg;

    if (PropogateErrorsCheckArgs(ep, ESAT_RANGE, 2))
	return FALSE;
    arg = ep->EP_argStack;
    r.ERD_lastCell.CR_row = ParseGetWord(arg + 5);
    r.ERD_lastCell.CR_column = ParseGetWord(arg + 7);
    Pop1Arg(ep);
    arg = ep->EP_argStack;
    r.ERD_firstCell.CR_row = ParseGetWord(arg + 1);
    r.ERD_firstCell.CR_column = ParseGetWord(arg + 3);
    Pop1Arg(ep);
    if (ParserEvalPushRange(ep, &r))
	return TRUE;
    /* (the cells are absolute already: no error replaced the range) */
    if (ASE_TYPE(ep->EP_argStack) & ESAT_RANGE)
	OrderRangeCells(ASE_DATA(ep->EP_argStack));
    return FALSE;
}

/*
 * The intersection of the ranges into range2; TRUE (and the error) if
 * they do not meet.  The values of range2 lose their absolute bit then.
 */
Boolean _pascal ParserEvalRangeIntersection(const EvalRangeData *range1,
					    EvalRangeData *range2, byte *error)
{
    word top = range1->ERD_firstCell.CR_row & CRC_VALUE;
    word bottom = range1->ERD_lastCell.CR_row & CRC_VALUE;
    word left = range1->ERD_firstCell.CR_column & CRC_VALUE;
    word right = range1->ERD_lastCell.CR_column & CRC_VALUE;

    range2->ERD_firstCell.CR_row &= CRC_VALUE;
    range2->ERD_firstCell.CR_column &= CRC_VALUE;
    range2->ERD_lastCell.CR_row &= CRC_VALUE;
    range2->ERD_lastCell.CR_column &= CRC_VALUE;
    if (top > range2->ERD_lastCell.CR_row ||
	bottom < range2->ERD_firstCell.CR_row) {
	*error = PSEE_ROW_OUT_OF_RANGE;
	return TRUE;
    }
    if (left > range2->ERD_lastCell.CR_column ||
	right < range2->ERD_firstCell.CR_column) {
	*error = PSEE_COLUMN_OUT_OF_RANGE;
	return TRUE;
    }
    if (top > range2->ERD_firstCell.CR_row)
	range2->ERD_firstCell.CR_row = top;
    if (bottom < range2->ERD_lastCell.CR_row)
	range2->ERD_lastCell.CR_row = bottom;
    if (left > range2->ERD_firstCell.CR_column)
	range2->ERD_firstCell.CR_column = left;
    if (right < range2->ERD_lastCell.CR_column)
	range2->ERD_lastCell.CR_column = right;
    range2->ERD_firstCell.CR_row |= CRC_ABSOLUTE;
    range2->ERD_firstCell.CR_column |= CRC_ABSOLUTE;
    range2->ERD_lastCell.CR_row |= CRC_ABSOLUTE;
    range2->ERD_lastCell.CR_column |= CRC_ABSOLUTE;
    return FALSE;
}

Boolean OpParserRangeIntersection(EvalParameters *ep)
{
    EvalRangeData r1, r2;
    byte error;
    Boolean err;

    if (PropogateErrorsCheckArgs(ep, ESAT_RANGE, 2))
	return FALSE;
    ParseGetRange(ASE_DATA(ep->EP_argStack), &r1);
    Pop1Arg(ep);
    ParseGetRange(ASE_DATA(ep->EP_argStack), &r2);
    err = ParserEvalRangeIntersection(&r1, &r2, &error);
    ParseSetRange(ASE_DATA(ep->EP_argStack), &r2);
    if (err)
	return PropogateError(ep, error, 1);
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* strings */

/*
 * The argument's text (a number as the asm wrote it, popped from the
 * float stack) after *out, at most *left characters.
 */
static void CopyArgString(byte *arg, char **out, word *left)
{
    char num[FLOAT_TO_ASCII_HUGE_BUF_LEN];
    const char *s;
    word len;

    if (ASE_TYPE(arg) & ESAT_NUMBER) {
	if (ASE_TYPE(arg) & ESAT_EMPTY)
	    return;
	FloatFloatToAscii_StdFormat(num, NULL, FFAF_NO_TRAIL_ZEROS,
				    DECIMAL_PRECISION, DECIMAL_PRECISION - 1);
	s = num;
	len = LocalStringLength(num);
    } else {
	s = ASE_STRING(arg);
	len = ASE_STRING_LENGTH(arg);
    }
    if (len > *left)
	len = *left;
    memcpy(*out, s, len);
    *out += len;
    *left = (word) (*left - len);
}

/*
 * a & b.  (The numbers come from the float stack as they are on it: the
 * text of the first argument is that of the top number.)
 */
static Boolean OpStringConcat(EvalParameters *ep)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE], *out = buf;
    byte *x2, *x1;
    word left = MAX_STRING_LENGTH;

    if (PropogateErrorsCheckArgs(ep, ESAT_STRING | ESAT_NUMBER, 2))
	return FALSE;
    x2 = ep->EP_argStack;
    Pop1Arg(ep);
    x1 = ep->EP_argStack;
    ep->EP_argStack = x2;
    CopyArgString(x1, &out, &left);
    CopyArgString(x2, &out, &left);
    ParserEvalPopNArgs(ep, 2);
    return ParserEvalPushStringConstant(ep, buf,
					(word) (MAX_STRING_LENGTH - left));
}

/* (by OperatorType; the graphic ones are their plain twins) */
OperatorHandler *const operatorHandlers[OP_GREATER_THAN_OR_EQUAL_GRAPHIC + 1] = {
    OpRangeSeparator,
    OpNegation,
    OpPercent,
    OpExponentiation,
    OpMultiplication,
    OpDivision,
    OpModulo,
    OpAddition,
    OpSubtraction,
    OpEqual,
    OpNotEqual,
    OpLessThan,
    OpGreaterThan,
    OpLessThanOrEqual,
    OpGreaterThanOrEqual,
    OpStringConcat,
    OpParserRangeIntersection,
    OpNotEqual,
    OpDivision,
    OpLessThanOrEqual,
    OpGreaterThanOrEqual
};
