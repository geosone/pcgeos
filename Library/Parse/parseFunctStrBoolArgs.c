/*
 * parseFunctStrBoolArgs.c -- after parseFunctStrBoolArgs.asm: the
 * string functions, the logical ones, and the special functions the
 * application gives (FILENAME, PAGE, PAGES).  A string function's
 * result replaces its string argument.
 *
 * Where the asm's REPEAT propagated an error with its locals' frame as
 * the parameters, and DoSpecialFunction with the number of the special
 * function as the count of arguments, here the right ones are taken.
 */
#include "parseInt.h"

#define ESAT_BOOLEAN	((NT_BOOLEAN) | ESAT_NUMBER)

/* CHAR(code): the character as a string */
Boolean FunctionChar(EvalParameters *ep, word nArgs)
{
    sdword d;
    char c;

    if (FunctionCheck1NumericArg(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    d = FloatFloatToDword();
    if ((word) ((dword) d >> 16) || (sword) d >= 256 ||
	!LocalIsPrintable((wchar) (word) d))
	return PropogateError(ep, PSEE_NUMBER_OUT_OF_RANGE, nArgs);
    Pop1Arg(ep);
    c = (char) d;
    if (ParserEvalPushStringConstant(ep, &c, 1))
	return PropogateError(ep, ep->EP_error, nArgs);
    return FALSE;
}

/* CLEAN(string): the argument as it is */
Boolean FunctionClean(EvalParameters *ep, word nArgs)
{
    if (FunctionCheckNArgs(ep, nArgs, 1))
	return PropogateError(ep, ep->EP_error, nArgs);
    return FALSE;
}

/* CODE(string): the code of the first character */
Boolean FunctionCode(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1StringArg(ep, nArgs);

    if (!err)
	FloatWordToFloat((byte) ASE_STRING(ep->EP_argStack)[0]);
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

/* EXACT(string1, string2): equal, case and all */
Boolean FunctionExact(EvalParameters *ep, word nArgs)
{
    byte *s2 = ep->EP_argStack, *s1;
    Boolean err;
    word len;

    err = FunctionCheckNArgs(ep, nArgs, 2) ||
	FunctionCheckArgType(ep, s2, ESAT_STRING);
    if (!err) {
	Pop1Arg(ep);
	s1 = ep->EP_argStack;
	ep->EP_argStack = s2;
	err = FunctionCheckArgType(ep, s1, ESAT_STRING);
	if (!err) {
	    len = ASE_STRING_LENGTH(s2);
	    if (len == ASE_STRING_LENGTH(s1) &&
		!memcmp(ASE_STRING(s2), ASE_STRING(s1), len))
		Float1();
	    else
		Float0();
	}
    }
    return FunctionCleanUpBooleanOp(ep, nArgs, err);
}

/*
 * FIND(substring, string, start): the offset of the substring in the
 * string from start on.
 */
Boolean FunctionFind(EvalParameters *ep, word nArgs)
{
    byte *top = ep->EP_argStack, *arg;
    const char *search = NULL, *string = NULL, *p;
    word searchLen = 0, stringLen = 0, start, left, n = nArgs;
    Boolean err;

    err = FunctionCheckNArgs(ep, nArgs, 3) ||
	FunctionCheckArgType(ep, top, ESAT_NUMBER);
    if (!err) {
	Pop1Arg(ep);
	arg = ep->EP_argStack;
	err = FunctionCheckArgType(ep, arg, ESAT_STRING);
	if (!err) {
	    stringLen = ASE_STRING_LENGTH(arg);
	    string = ASE_STRING(arg);
	    Pop1Arg(ep);
	    arg = ep->EP_argStack;
	    err = FunctionCheckArgType(ep, arg, ESAT_STRING);
	    if (!err) {
		searchLen = ASE_STRING_LENGTH(arg);
		search = ASE_STRING(arg);
	    }
	}
	ep->EP_argStack = top;
    }
    if (err)
	return FunctionCleanUpNumOp(ep, nArgs, err);
    err = StringOpGetIntArg(ep, &n, &start);
    ep->EP_argStack = top;
    if (err)
	return FunctionCleanUpNumOp(ep, nArgs, err);
    if (!searchLen || (sword) (stringLen - start) < 0)
	goto notFound;
    p = string + start;
    left = (word) (stringLen - start);
    for (;;) {
	/* (repne scasb for the first character) */
	while (left && *p != *search) {
	    p++;
	    left--;
	}
	if (!left)
	    goto notFound;
	p++;
	left--;
	if ((sword) left < (sword) (searchLen - 1))
	    goto notFound;
	if (!memcmp(p, search + 1, (size_t) (searchLen - 1)))
	    break;
    }
    FloatWordToFloat((word) (p - 1 - string));
    return FunctionCleanUpNumOp(ep, nArgs, FALSE);
notFound:
    return FunctionCleanUpNumOp(ep, nArgs, EvalError(ep, PSEE_GEN_ERR));
}

/* the count characters from start of the string on top as the result */
static Boolean FunctionDoMid(EvalParameters *ep, word count, word start)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE];
    byte *arg = ep->EP_argStack;
    word len = ASE_STRING_LENGTH(arg);

    if (!count || start >= len) {
	count = 0;
    } else if (len - start < count) {
	count = (word) (len - start);
    }
    memcpy(buf, ASE_STRING(arg) + start, count);
    return ReplaceWithString(ep, buf, count);
}

/* LEFT(string, n) */
Boolean FunctionLeft(EvalParameters *ep, word nArgs)
{
    word n = nArgs, count;

    if (FunctionCheckNArgs(ep, n, 2) || StringOpGetIntArg(ep, &n, &count) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING) ||
	FunctionDoMid(ep, count, 0))
	return PropogateError(ep, ep->EP_error, n);
    return FALSE;
}

/* MID(string, start, n) */
Boolean FunctionMid(EvalParameters *ep, word nArgs)
{
    word n = nArgs, count, start;

    if (FunctionCheckNArgs(ep, n, 3) || StringOpGetIntArg(ep, &n, &count) ||
	StringOpGetIntArg(ep, &n, &start) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING) ||
	FunctionDoMid(ep, count, start))
	return PropogateError(ep, ep->EP_error, n);
    return FALSE;
}

/* RIGHT(string, n) */
Boolean FunctionRight(EvalParameters *ep, word nArgs)
{
    word n = nArgs, count, len;

    if (FunctionCheckNArgs(ep, n, 2) || StringOpGetIntArg(ep, &n, &count) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING))
	return PropogateError(ep, ep->EP_error, n);
    len = ASE_STRING_LENGTH(ep->EP_argStack);
    if (FunctionDoMid(ep, count, len >= count ? (word) (len - count) : 0))
	return PropogateError(ep, ep->EP_error, n);
    return FALSE;
}

Boolean FunctionLength(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1StringArg(ep, nArgs);

    if (!err)
	FloatWordToFloat(ASE_STRING_LENGTH(ep->EP_argStack));
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

/* LOWER and UPPER: the string in place */
Boolean FunctionLower(EvalParameters *ep, word nArgs)
{
    word len;

    if (FunctionCheck1StringArg(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    len = ASE_STRING_LENGTH(ep->EP_argStack);
    if (len)
	LocalDowncaseString(ASE_STRING(ep->EP_argStack), len);
    return FALSE;
}

Boolean FunctionUpper(EvalParameters *ep, word nArgs)
{
    word len;

    if (FunctionCheck1StringArg(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    len = ASE_STRING_LENGTH(ep->EP_argStack);
    if (len)
	LocalUpcaseString(ASE_STRING(ep->EP_argStack), len);
    return FALSE;
}

/* PROPER: the first letter of each word upper case, the others lower */
Boolean FunctionProper(EvalParameters *ep, word nArgs)
{
    char *s;
    word len;
    Boolean inWord = FALSE;

    if (FunctionCheck1StringArg(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    s = ASE_STRING(ep->EP_argStack);
    for (len = ASE_STRING_LENGTH(ep->EP_argStack); len; len--, s++) {
	if (!LocalIsAlpha((byte) *s)) {
	    inWord = FALSE;
	} else if (!inWord) {
	    *s = (char) LocalUpcaseChar((byte) *s);
	    inWord = TRUE;
	} else {
	    *s = (char) LocalDowncaseChar((byte) *s);
	}
    }
    return FALSE;
}

/* REPEAT(string, n) */
Boolean FunctionRepeat(EvalParameters *ep, word nArgs)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE];
    word n = nArgs, count, len;
    dword total;
    char *p;

    if (FunctionCheckNArgs(ep, n, 2) || StringOpGetIntArg(ep, &n, &count) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING))
	return PropogateError(ep, ep->EP_error, n);
    len = ASE_STRING_LENGTH(ep->EP_argStack);
    total = (dword) count * len;
    if (total > MAX_STRING_LENGTH)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    for (p = buf; p < buf + total; p += len)
	memcpy(p, ASE_STRING(ep->EP_argStack), len);
    if (ReplaceWithString(ep, buf, (word) total))
	return PropogateError(ep, ep->EP_error, 1);
    return FALSE;
}

/* REPLACE(original, start, num, replacement) */
Boolean FunctionReplace(EvalParameters *ep, word nArgs)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE];
    const char *str1, *str2;
    word n = nArgs, len1, len2, start, num;
    byte *arg;

    if (FunctionCheckNArgs(ep, n, 4) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING))
	return PropogateError(ep, ep->EP_error, n);
    arg = ep->EP_argStack;
    str2 = ASE_STRING(arg);
    len2 = ASE_STRING_LENGTH(arg);
    Pop1Arg(ep);
    n--;
    if (StringOpGetIntArg(ep, &n, &num) || StringOpGetIntArg(ep, &n, &start) ||
	FunctionCheckArgType(ep, ep->EP_argStack, ESAT_STRING))
	return PropogateError(ep, ep->EP_error, n);
    arg = ep->EP_argStack;
    str1 = ASE_STRING(arg);
    len1 = ASE_STRING_LENGTH(arg);
    if ((sword) (start + num) > (sword) len1 ||
	(word) (len1 - num + len2) > MAX_STRING_LENGTH)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    memcpy(buf, str1, start);
    memcpy(buf + start, str2, len2);
    memcpy(buf + start + len2, str1 + start + num,
	   (size_t) (len1 - start - num));
    if (ReplaceWithString(ep, buf, (word) (len1 - num + len2)))
	return PropogateError(ep, ep->EP_error, 1);
    return FALSE;
}

/* STRING(value, places): the number as text */
Boolean FunctionString(EvalParameters *ep, word nArgs)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE];
    word n = nArgs, places, len;

    if (FunctionCheckNNumericArgs(ep, n, 2) || GetByteArg(ep, &n, &places))
	return PropogateError(ep, ep->EP_error, n);
    if ((sword) places > DECIMAL_PRECISION)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    len = FloatFloatToAscii_StdFormat(buf, NULL, 0, DECIMAL_PRECISION,
				      places);
    if (ReplaceWithString(ep, buf, len))
	return PropogateError(ep, ep->EP_error, n);
    return FALSE;
}

/*
 * TRIM: no leading spaces, one for each run of spaces and tabs.  (The
 * last space goes only if the last character read was one: a trailing
 * tab after a space leaves it, as in the asm; and after 255 blanks in a
 * row one more is kept.)
 */
Boolean FunctionTrim(EvalParameters *ep, word nArgs)
{
    char buf[MAX_STRING_LENGTH_BUF_SIZE];
    const char *s;
    word len, n = 0;
    byte state = 0;
    char c = 0;

    if (FunctionCheck1StringArg(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    len = ASE_STRING_LENGTH(ep->EP_argStack);
    if (!len)
	return FALSE;
    for (s = ASE_STRING(ep->EP_argStack); len; len--) {
	c = *s++;
	if (c != ' ' && c != '\t') {
	    state = 0xff;
	} else if (!++state) {
	    c = ' ';
	} else {
	    continue;
	}
	buf[n++] = c;
    }
    if (n && c == ' ')
	n--;
    if (ReplaceWithString(ep, buf, n))
	return PropogateError(ep, ep->EP_error, 1);
    return FALSE;
}

/* VALUE(string): the number in the string, 0 for an empty one */
Boolean FunctionValue(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1StringArg(ep, nArgs);
    word len;

    if (!err) {
	len = ASE_STRING_LENGTH(ep->EP_argStack);
	if (!len)
	    Float0();
	else if (FloatAsciiToFloat(FAF_PUSH_RESULT, len,
				   ASE_STRING(ep->EP_argStack), NULL))
	    err = EvalError(ep, PSEE_WRONG_TYPE);
    }
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

/* ------------------------------------------------------------------ */
/* logical */

/* AND of two numbers: 1 unless one is 0 */
static void FuncAndNums(void)
{
    if (FloatEq0()) {
	FloatDrop();
	Float0();
    } else if (FloatEq0()) {
	Float0();
    } else {
	Float1();
    }
}

static void FuncOrNums(void)
{
    if (!FloatEq0()) {
	FloatDrop();
	Float1();
    } else if (!FloatEq0()) {
	Float1();
    } else {
	Float0();
    }
}

Boolean FunctionAnd(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_floatOp = FuncAndNums;
    fe.FE_argsReq = 2;
    fe.FE_returnSingleArg = TRUE;
    err = ProcessListOfArgs(&fe);
    if (!err && fe.FE_cellCount < 2)
	err = EvalError(ep, PSEE_BAD_ARG_COUNT);
    return FunctionChangeArgToBoolean(ep,
			FunctionCleanUpNumOpWithFunctionEnv(&fe, err));
}

Boolean FunctionOr(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_floatOp = FuncOrNums;
    fe.FE_argsReq = 2;
    fe.FE_returnSingleArg = TRUE;
    err = ProcessListOfArgs(&fe);
    return FunctionChangeArgToBoolean(ep,
			FunctionCleanUpNumOpWithFunctionEnv(&fe, err));
}

Boolean FunctionFalse(EvalParameters *ep, word nArgs)
{
    return FunctionReturnFalse(ep, nArgs, FunctionCheck0Args(ep, nArgs));
}

Boolean FunctionTrue(EvalParameters *ep, word nArgs)
{
    return FunctionReturnTrue(ep, nArgs, FunctionCheck0Args(ep, nArgs));
}

/* the number of the argument is not needed (the error stays) */
static Boolean ConsumeOneNumericArg(EvalParameters *ep, Boolean err)
{
    if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	FloatDrop();
    return err;
}

Boolean FunctionIsErr(EvalParameters *ep, word nArgs)
{
    Boolean err = ConsumeOneNumericArg(ep, FunctionCheckNArgs(ep, nArgs, 1));

    if (err || !(ASE_TYPE(ep->EP_argStack) & ESAT_ERROR))
	return FunctionReturnFalse(ep, nArgs, err);
    return FunctionReturnTrue(ep, nArgs, FALSE);
}

/* ISNUMBER: a number, or an empty cell */
Boolean FunctionIsNumber(EvalParameters *ep, word nArgs)
{
    Boolean err = ConsumeOneNumericArg(ep, FunctionCheckNArgs(ep, nArgs, 1));
    byte type = ASE_TYPE(ep->EP_argStack);

    if (err || (!(type & ESAT_NUMBER) &&
		((type & ESAT_ERROR) || !(type & ESAT_EMPTY))))
	return FunctionReturnFalse(ep, nArgs, err);
    return FunctionReturnTrue(ep, nArgs, FALSE);
}

Boolean FunctionIsString(EvalParameters *ep, word nArgs)
{
    Boolean err = ConsumeOneNumericArg(ep, FunctionCheckNArgs(ep, nArgs, 1));

    if (err || !(ASE_TYPE(ep->EP_argStack) & ESAT_STRING))
	return FunctionReturnFalse(ep, nArgs, err);
    return FunctionReturnTrue(ep, nArgs, FALSE);
}

/* ------------------------------------------------------------------ */
/* the special functions: CT_SPECIAL_FUNCTION pushes their value */

static Boolean DoSpecialFunction(EvalParameters *ep, word nArgs,
				 SpecialFunctions sf)
{
    if (FunctionCheck0Args(ep, nArgs))
	return PropogateError(ep, ep->EP_error, nArgs);
    if (CallSpecialFunction(ep, sf))
	return PropogateError(ep, ep->EP_error, 0);
    return FALSE;
}

Boolean FunctionFilename(EvalParameters *ep, word nArgs)
{
    return DoSpecialFunction(ep, nArgs, SF_FILENAME);
}

Boolean FunctionPage(EvalParameters *ep, word nArgs)
{
    return DoSpecialFunction(ep, nArgs, SF_PAGE);
}

Boolean FunctionPages(EvalParameters *ep, word nArgs)
{
    return DoSpecialFunction(ep, nArgs, SF_PAGES);
}
