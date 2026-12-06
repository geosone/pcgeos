/*
 * parseFunctFixedArgs.c -- after parseFunctFixedArgs.asm: the functions
 * of a fixed number of arguments (the financial ones, CHOOSE, IF, INDEX,
 * the lookups, IRR and NPV...).  The numbers are worked on the float
 * stack, the first argument deepest.
 *
 * Where the asm took an error from the carry of its last Float routine,
 * ParseFloatError looks at what that routine left on top.  In HLOOKUP,
 * INDEX and the lookups' search the asm propagated some errors with its
 * locals' frame as the parameters, or with a count of arguments already
 * gone; here the errors replace what is left of the arguments.
 */
#include "parseInt.h"

/* the result of a float computation that succeeded so far */
static Boolean FloatResult(EvalParameters *ep, word nArgs, Boolean err)
{
    if (!err)
	err = ParseFloatError(ep);
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

Boolean FunctionATan2(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNumericArgs(ep, nArgs, 2);

    if (!err)
	FloatArcTan2();
    return FloatResult(ep, nArgs, err);
}

/* CHOOSE(index, value0, value1, ...): a range chosen is summed */
Boolean FunctionChoose(EvalParameters *ep, word nArgs)
{
    byte *top = ep->EP_argStack;
    word n, nNumbers = 0, i;
    sdword d;
    sword index;
    Boolean err;

    if (nArgs < 2) {
	err = EvalError(ep, PSEE_BAD_ARG_COUNT);
	goto done;
    }
    n = (word) (nArgs - 1);
    for (i = n; i; i--) {
	if (ASE_TYPE(ep->EP_argStack) & ESAT_NUMBER)
	    nNumbers++;
	Pop1Arg(ep);
    }
    err = FunctionCheckArgType(ep, ep->EP_argStack, ESAT_NUMBER);
    ep->EP_argStack = top;
    if (err)
	goto done;
    FloatPick((word) (nNumbers + 1));
    d = FloatFloatToDword();
    index = (sword) d;
    /* (the asm compared signed, and went on with an index above 32767) */
    if ((word) ((dword) d >> 16) || index >= (sword) n || index < 0) {
	err = EvalError(ep, PSEE_GEN_ERR);
	goto done;
    }
    StacksRotateUp(ep, (word) (n - index));
    StacksRotateDown(ep, (word) (n + 1));
    StacksDropNArgs(ep, n);
done:
    if (err)
	return PropogateError(ep, ep->EP_error, nArgs);
    if (ASE_TYPE(ep->EP_argStack) & ESAT_RANGE)
	return FunctionSum(ep, 1);
    return FALSE;
}

/*
 * The columns or rows of a range (lastValue - firstValue + 1), 1 for a
 * number on top.
 */
static Boolean RangeSize(EvalParameters *ep, word nArgs, word offset)
{
    byte *arg = ep->EP_argStack;
    word n;
    Boolean err;

    if (!FunctionCheck1RangeArg(ep, nArgs)) {
	n = (word) ((ParseGetWord(arg + 5 + offset) & CRC_VALUE) -
		    (ParseGetWord(arg + 1 + offset) & CRC_VALUE) + 1);
    } else {
	err = FunctionCheckArgType(ep, arg, ESAT_NUMBER);
	if (err)
	    return FunctionCleanUpNumOp(ep, nArgs, err);
	n = 1;
    }
    FloatWordToFloat(n);
    FloatAbs();
    return FunctionCleanUpNumOp(ep, nArgs, FALSE);
}

Boolean FunctionCols(EvalParameters *ep, word nArgs)
{
    return RangeSize(ep, nArgs, 2);
}

Boolean FunctionRows(EvalParameters *ep, word nArgs)
{
    return RangeSize(ep, nArgs, 0);
}

/* CTERM(interest, future, present): ln(future / present) / ln(1 + i) */
Boolean FunctionCTerm(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatDivide();
	FloatLn();
	FloatSwap();
	FloatLn1plusX();
	FloatDivide();
    }
    return FloatResult(ep, nArgs, err);
}

static void DropFloats(word n)
{
    while (n--)
	FloatDrop();
}

/*
 * The double-declining balance: on the float stack cost, salvage, life,
 * period and the rate (2 / life).
 */
static Boolean FuncDBCommon(EvalParameters *ep)
{
    FloatNum sumDeprec;
    Boolean doLastPeriod = FALSE;
    sword r;
    sdword d;
    word period;

    FloatRollDown(5);			/* rate cost salvage life period */
    r = FloatComp();
    if (r < 0) {			/* life < period */
	DropFloats(5);
	Float0();
	return FALSE;
    }
    if (!r)
	doLastPeriod = TRUE;
    d = FloatFloatToDword();
    if ((word) ((dword) d >> 16) || !(word) d)
	return EvalError(ep, PSEE_GEN_ERR);
    period = (word) d;
    FloatDrop();
    Float0();
    FloatPopNumber(&sumDeprec);
    FloatOver();
    FloatSwap();
    FloatSub();				/* rate cost cost-salvage */
    FloatRollDown(3);			/* X=cost-salvage rate value */
    for (;;) {
	FloatOver();
	FloatOver();
	FloatMultiply();		/* X R V RV */
	FloatPick(4);
	FloatOver();
	FloatSub();			/* X R V RV X-RV */
	FloatPushNumber(&sumDeprec);
	r = FloatComp();
	FloatSwap();
	FloatDrop();			/* X R V RV S */
	if (r < 0) {
	    if (period >= 2) {
		DropFloats(5);
		Float0();
		return FALSE;
	    }
	    FloatPick(5);
	    FloatSwap();
	    FloatSub();
	    goto take5th;
	}
	if (!--period)
	    break;
	FloatOver();
	FloatAdd();
	FloatPopNumber(&sumDeprec);
	FloatSub();
    }
    if (doLastPeriod) {
	FloatPick(5);
	r = FloatComp();
	FloatSwap();
	FloatSub();
	if (r < 0)
	    goto take5th;
	/* (the asm took the 4th of these five, leaving X below) */
    } else {
	FloatDrop();
    }
    FloatRollDown(4);
    if (ParseFloatError(ep)) {
	DropFloats(3);
	return TRUE;
    }
    DropFloats(3);
    return FALSE;
take5th:
    FloatRollDown(5);
    if (ParseFloatError(ep)) {
	DropFloats(4);
	return TRUE;
    }
    DropFloats(4);
    return FALSE;
}

/* DDB(cost, salvage, life, period) */
Boolean FunctionDDB(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 4);

    if (!err) {
	FloatOver();
	FloatDup();
	if (!FloatGt0()) {
	    err = EvalError(ep, PSEE_NUMBER_OUT_OF_RANGE);
	} else {
	    Float2();
	    FloatSwap();
	    FloatDivide();
	    err = FuncDBCommon(ep);
	}
    }
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

Boolean FunctionErr(EvalParameters *ep, word nArgs)
{
    return PropogateError(ep, PSEE_GEN_ERR, nArgs);
}

Boolean FunctionNA(EvalParameters *ep, word nArgs)
{
    return PropogateError(ep, PSEE_NA, nArgs);
}

Boolean FunctionFact(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err)
	FloatFactorial();
    return FloatResult(ep, nArgs, err);
}

/* FV(payments, interest, term): p * ((1 + i)^t - 1) / i, p * t for 0 */
Boolean FunctionFV(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatOver();
	if (FloatEq0()) {
	    FloatSwap();
	    FloatDrop();
	} else {
	    FloatOver();
	    Float1();
	    FloatAdd();
	    FloatSwap();
	    FloatExponential();
	    Float1();
	    FloatSub();
	    FloatSwap();
	    FloatDivide();
	}
	FloatMultiply();
    }
    return FloatResult(ep, nArgs, err);
}

/* ------------------------------------------------------------------ */
/* the lookups */

/* the cell at RIS_curRow/RIS_curCol pushed */
static Boolean LookupDerefCell(EvalParameters *ep, RangeInfo *ri)
{
    return CallDerefCell(ep, ri->RIS_curRow, ri->RIS_curCol,
			 DF_DONT_POP_ARGUMENT);
}

/*
 * The flags of the key (below) against the cell's value (on top), as
 * the asm's jl and jg read them; TRUE (and the error) if they cannot
 * be compared.
 */
static Boolean LookupDoCompare(EvalParameters *ep, byte *flags)
{
    byte *cell = ep->EP_argStack, *key;
    word klen, clen;
    sword r;
    Boolean err;

    Pop1Arg(ep);
    key = ep->EP_argStack;
    ep->EP_argStack = cell;
    if (ASE_TYPE(cell) & ESAT_NUMBER) {
	if (FunctionCheckArgType(ep, key, ESAT_NUMBER))
	    return TRUE;
	r = FloatComp();
	*flags = (byte) (r < 0 ? CF_SIGN : !r ? CF_ZERO : 0);
	return FALSE;
    }
    if (!(ASE_TYPE(cell) & ESAT_STRING))
	return EvalError(ep, PSEE_WRONG_TYPE);
    err = FunctionCheckArgType(ep, key, ESAT_STRING);
    if (err)
	return TRUE;
    klen = ASE_STRING_LENGTH(key);
    clen = ASE_STRING_LENGTH(cell);
    if (klen == clen) {
	*flags = ParseCmpStringsNoCaseFlags(ASE_STRING(key), ASE_STRING(cell),
					    klen);
    } else if ((sword) klen > (sword) clen) {
	*flags = ParseCmpStringsNoCaseFlags(ASE_STRING(key), ASE_STRING(cell),
					    clen);
	if (*flags & CF_ZERO)
	    *flags = (byte) (!clen ? CF_ZERO : (clen & 0x8000) ? CF_SIGN : 0);
    } else {
	*flags = ParseCmpStringsNoCaseFlags(ASE_STRING(key), ASE_STRING(cell),
					    klen);
	if (*flags & CF_ZERO)
	    *flags = (byte) ((word) (klen - clen) & 0x8000 ? CF_SIGN :
			     klen == clen ? CF_ZERO : 0);
    }
    return FALSE;
}

/* the next cell of the search; TRUE past the end */
static Boolean LookupGetNextCell(RangeInfo *ri)
{
    if (ri->RIS_searchFlag & LSF_VERTICAL)
	return ++ri->RIS_curRow > ri->RIS_rowBot;
    return ++ri->RIS_curCol > ri->RIS_columnRight;
}

static Boolean LookupGetPrevCell(EvalParameters *ep, RangeInfo *ri)
{
    if (ri->RIS_curRow == ri->RIS_rowTop &&
	ri->RIS_curCol == ri->RIS_columnLeft)
	return EvalError(ep, PSEE_GEN_ERR);
    if (ri->RIS_searchFlag & LSF_VERTICAL)
	ri->RIS_curRow--;
    else
	ri->RIS_curCol--;
    return FALSE;
}

/*
 * Search the range (down or across) for the last cell not greater than
 * the key on top; push the cell offset from it.  The key is dropped.
 */
static Boolean LookupDoSearch(EvalParameters *ep, RangeInfo *ri, byte flag)
{
    byte flags;

    ri->RIS_searchFlag = flag;
    ri->RIS_curRow = ri->RIS_rowTop;
    ri->RIS_curCol = ri->RIS_columnLeft;
    for (;;) {
	if (LookupDerefCell(ep, ri)) {
	    StacksDropNArgs(ep, 1);
	    return TRUE;
	}
	if (LookupDoCompare(ep, &flags)) {
	    StacksDropNArgs(ep, 2);
	    return TRUE;
	}
	if (flags & CF_SIGN) {			/* key < cell */
	    StacksDropNArgs(ep, 2);
	    break;
	}
	if (flags & CF_ZERO) {			/* found */
	    StacksDropNArgs(ep, 2);
	    goto found;
	}
	StacksDropArg(ep);
	if (LookupGetNextCell(ri)) {
	    StacksDropArg(ep);
	    break;
	}
    }
    if (LookupGetPrevCell(ep, ri))
	return TRUE;
found:
    if (ri->RIS_searchFlag & LSF_VERTICAL)
	ri->RIS_curCol = (word) (ri->RIS_curCol + ri->RIS_colOffset);
    else
	ri->RIS_curRow = (word) (ri->RIS_curRow + ri->RIS_rowOffset);
    return LookupDerefCell(ep, ri);
}

/* HLOOKUP(value, range, row_offset) */
Boolean FunctionHLookup(EvalParameters *ep, word nArgs)
{
    RangeInfo ri;
    word n = nArgs, offset;

    if (FunctionCheckNArgs(ep, n, 3) || GetWordArg(ep, &n, &offset))
	return PropogateError(ep, ep->EP_error, n);
    ri.RIS_rowOffset = offset;
    if (!(ASE_TYPE(ep->EP_argStack) & ESAT_RANGE))
	return PropogateError(ep, PSEE_WRONG_TYPE, n);
    InitRangeInfo(&ri, ep->EP_argStack);
    Pop1Arg(ep);
    n--;
    if ((word) (ri.RIS_rowTop + ri.RIS_rowOffset) > ri.RIS_rowBot)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    if (LookupDoSearch(ep, &ri, 0))
	return PropogateError(ep, ep->EP_error, 0);
    return FALSE;
}

/* VLOOKUP(value, range, column_offset) */
Boolean FunctionVLookup(EvalParameters *ep, word nArgs)
{
    RangeInfo ri;
    word n = nArgs, offset;

    if (FunctionCheckNArgs(ep, n, 3) || GetWordArg(ep, &n, &offset))
	return PropogateError(ep, ep->EP_error, n);
    ri.RIS_colOffset = offset;
    if (!(ASE_TYPE(ep->EP_argStack) & ESAT_RANGE))
	return PropogateError(ep, PSEE_GEN_ERR, n);
    InitRangeInfo(&ri, ep->EP_argStack);
    Pop1Arg(ep);
    n--;
    if ((word) (ri.RIS_columnLeft + ri.RIS_colOffset) > ri.RIS_columnRight)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    if (LookupDoSearch(ep, &ri, LSF_VERTICAL))
	return PropogateError(ep, ep->EP_error, 0);
    return FALSE;
}

/* IF(logical, true_value, false_value) */
Boolean FunctionIf(EvalParameters *ep, word nArgs)
{
    byte type;

    if (FunctionCheckNArgs(ep, nArgs, 3))
	return PropogateError(ep, ep->EP_error, nArgs);
    StacksRotateUp(ep, 3);
    type = ASE_TYPE(ep->EP_argStack);
    if (type & (ESAT_RANGE | ESAT_ERROR))
	return PropogateError(ep, PSEE_GEN_ERR, nArgs);
    if (!(type & (ESAT_EMPTY | ESAT_STRING))) {
	FloatDup();
	if (!FloatEq0()) {
	    StacksDropArg(ep);
	    StacksDropArg(ep);
	    return FALSE;
	}
    }
    StacksDropArg(ep);
    StacksRotateUp(ep, 2);
    StacksDropArg(ep);
    return FALSE;
}

/* INDEX(range, column_offset, row_offset): the cell pushed */
Boolean FunctionIndex(EvalParameters *ep, word nArgs)
{
    RangeInfo ri;
    word n = nArgs, column;

    if (FunctionCheckNArgs(ep, n, 3))
	return PropogateError(ep, ep->EP_error, n);
    StacksRotateUp(ep, 3);
    if (!(ASE_TYPE(ep->EP_argStack) & ESAT_RANGE))
	return PropogateError(ep, PSEE_GEN_ERR, n);
    InitRangeInfo(&ri, ep->EP_argStack);
    Pop1Arg(ep);
    n--;
    if (GetWordArg(ep, &n, &ri.RIS_rowOffset) ||
	GetWordArg(ep, &n, &ri.RIS_colOffset))
	return PropogateError(ep, ep->EP_error, n);
    column = (word) (ri.RIS_columnLeft + ri.RIS_colOffset);
    if (column > ri.RIS_columnRight ||
	(word) (ri.RIS_rowTop + ri.RIS_rowOffset) > ri.RIS_rowBot)
	return PropogateError(ep, PSEE_GEN_ERR, n);
    StacksDropNArgs(ep, n);
    if (CallDerefCell(ep, (word) (ri.RIS_rowTop + ri.RIS_rowOffset), column,
		      DF_DONT_POP_ARGUMENT))
	return PropogateError(ep, ep->EP_error, 0);
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* NPV and IRR */

/*
 * NPV over the cells: the first makes base (1 + rate), factor and sum
 * of the float stack, the others add value / factor.
 */
static Boolean NPVCallback(FunctionEnv *fe)
{
    if (fe->FE_cellCount == 1) {
	FloatSwap();
	Float1();
	FloatAdd();
	FloatDup();
	FloatRot();
	FloatOver();
	FloatDivide();
    } else {
	FloatPick(3);
	FloatPick(5);
	FloatMultiply();
	FloatRoll(4);
	FloatDrop();
	FloatSwap();
	FloatOver();
	FloatDivide();
	FloatRot();
	FloatAdd();
    }
    return ParseFloatError(fe->FE_ep);
}

/* NPV(interest, range); IRR's own call has checked the arguments */
static Boolean NPVLow(EvalParameters *ep, word nArgs, Boolean checked)
{
    FunctionEnv fe;
    byte *top = ep->EP_argStack;
    Boolean err = FALSE;

    InitFunctionEnv(&fe, ep, nArgs);
    if (!checked) {
	err = FunctionCheckNArgs(ep, nArgs, 2) ||
	    FunctionCheckArgType(ep, top, ESAT_RANGE);
	if (!err) {
	    Pop1Arg(ep);
	    err = FunctionCheckArgType(ep, ep->EP_argStack, ESAT_NUMBER);
	    ep->EP_argStack = top;
	}
    }
    if (!err) {
	fe.FE_routine = NPVCallback;
	fe.FE_argsReq = 1;
	err = DoRangeEnum(&fe) || FunctionCheckIntermediateResultCount(ep, 3);
    }
    if (!err) {
	FloatSwap();
	FloatDrop();
	FloatSwap();
	err = ParseFloatError(ep);
	FloatDrop();
    }
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

Boolean FunctionNPV(EvalParameters *ep, word nArgs)
{
    return NPVLow(ep, nArgs, FALSE);
}

/*
 * The NPV of the range at the guess on top of the float stack, as if
 * NPV(guess, range) were evaluated: the result left on the float stack.
 */
static Boolean IRRCallNPV(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    EvalRangeData range;
    word depth, nNumeric;
    byte error;

    ParseGetRange(ASE_DATA(ep->EP_argStack), &range);
    if (ParserEvalPushArgument(ep, ESAT_NUMBER, 0))
	return TRUE;
    FloatDup();
    if (ParserEvalPushRange(ep, &range)) {
	Pop1Arg(ep);
	return TRUE;
    }
    depth = FloatDepth();
    nNumeric = GetNumberOfNumericArgs(ep, 2);
    if (NPVLow(ep, 2, TRUE))
	return TRUE;
    if (ASE_TYPE(ep->EP_argStack) & ESAT_ERROR) {
	FunctionErrorFixupFPStack(depth, nNumeric);
	error = ASE_ERROR(ep->EP_argStack);
	Pop1Arg(ep);
	return EvalError(ep, error);
    }
    Pop1Arg(ep);
    return FALSE;
}

/* the guess moved halfway towards the bound the NPV's sign points to */
static void IRRAdjustGuess(FunctionEnv *fe)
{
    sword r;

    fe->FE_miscFlag = 0;
    Float0();
    r = FloatComp();
    FloatDrop();
    FloatDrop();
    FloatDup();
    if (r > 0) {
	FloatPopNumber(&fe->FE_result2);	/* the lower bound */
    } else {
	fe->FE_miscFlag = 0xff;
	FloatPopNumber(&fe->FE_result3);	/* the upper bound */
    }
    FloatPushNumber(&fe->FE_result3);
    FloatPushNumber(&fe->FE_result2);
    FloatSub();
    FloatDivide2();
    if (fe->FE_miscFlag)
	FloatNegate();
    FloatAdd();
}

/* bisect until |NPV| is within 1/10^5 */
static Boolean IRRDoSearch(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    sword r;
    Boolean nan;

    Float10ToTheX(FUNCTION_IRR_THRESHOLD_EXP);
    FloatInverse();
    FloatPopNumber(&fe->FE_result1);		/* the threshold */
    FloatMinus1();
    FloatPopNumber(&fe->FE_result2);
    Float1();
    FloatPopNumber(&fe->FE_result3);
    fe->FE_loopCount = FUNCTION_IRR_LOOP_COUNT;
    for (;;) {
	if (IRRCallNPV(fe))
	    return TRUE;
	FloatDup();
	FloatAbs();
	FloatPushNumber(&fe->FE_result1);
	r = FloatComp();
	FloatDrop();
	FloatDrop();
	if (r <= 0) {
	    FloatDrop();
	    return FALSE;
	}
	IRRAdjustGuess(fe);
	nan = ParseFloatError(ep);
	if (!--fe->FE_loopCount || nan)
	    return EvalError(ep, PSEE_NUMBER_OUT_OF_RANGE);
    }
}

/* IRR(guess, range) */
Boolean FunctionIRR(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    byte *top = ep->EP_argStack;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    err = FunctionCheckNArgs(ep, nArgs, 2) ||
	FunctionCheckArgType(ep, top, ESAT_RANGE);
    if (!err) {
	Pop1Arg(ep);
	err = FunctionCheckArgType(ep, ep->EP_argStack, ESAT_NUMBER);
	ep->EP_argStack = top;
    }
    if (!err)
	err = IRRDoSearch(&fe);
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

/* ------------------------------------------------------------------ */

Boolean FunctionMod(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNumericArgs(ep, nArgs, 2);

    if (!err)
	FloatMod();
    return FloatResult(ep, nArgs, err);
}

/* N: the first cell of a range, a number, else 0 (as booleans) */
static Boolean NDerefCell(FunctionEnv *fe, word row, word column)
{
    EvalParameters *ep = fe->FE_ep;
    EvalStackArgumentType type;
    byte code = 0, argError;
    Boolean err;

    if (CallDerefCell(ep, row, column, DF_DONT_POP_ARGUMENT)) {
	err = TRUE;
	code = ep->EP_error;
	type = (byte) row;
	argError = (byte) (row >> 8);
    } else {
	err = FALSE;
	type = ASE_TYPE(ep->EP_argStack);
	argError = ASE_ERROR(ep->EP_argStack);
	if (!(type & ESAT_NUMBER)) {
	    code = PSEE_WRONG_TYPE;
	    err = TRUE;
	}
	Pop1Arg(ep);
    }
    fe->FE_curArgType = type;
    if (err) {
	if (type & ESAT_ERROR) {
	    code = argError;
	    fe->FE_errorPropagated = TRUE;
	}
	fe->FE_errorCode = code;
	return EvalError(ep, code);
    }
    if (!(type & ESAT_EMPTY))
	fe->FE_numCount++;
    return FALSE;
}

#define ESAT_BOOLEAN	((NT_BOOLEAN) | ESAT_NUMBER)

Boolean FunctionN(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    byte *arg = ep->EP_argStack;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    err = FunctionCheckNArgs(ep, nArgs, 1);
    if (err)
	return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
    if (ASE_TYPE(arg) & ESAT_ERROR)
	return FunctionCleanUpNumOpWithFunctionEnv(&fe,
					EvalError(ep, ASE_ERROR(arg)));
    if (ASE_TYPE(arg) & ESAT_RANGE) {
	err = NDerefCell(&fe, ParseGetWord(arg + 1) & CRC_VALUE,
			 ParseGetWord(arg + 3) & CRC_VALUE);
	if (!err || fe.FE_errorPropagated)
	    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
    } else if (ASE_TYPE(arg) & ESAT_NUMBER) {
	return ArgStackPopAndLeaveArgType(ep, fe.FE_numArgs, ESAT_BOOLEAN);
    }
    Float0();
    return ArgStackPopAndLeaveArgType(ep, fe.FE_numArgs, ESAT_BOOLEAN);
}

Boolean FunctionPi(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck0Args(ep, nArgs);

    if (!err)
	FloatPi();
    return FloatResult(ep, nArgs, err);
}

/* PMT(principal, interest, term): p * i / (1 - (1 + i)^-t), p / t for 0 */
Boolean FunctionPMT(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatOver();
	if (FloatEq0()) {
	    FloatSwap();
	    FloatDrop();
	    FloatDivide();
	} else {
	    FloatNegate();
	    FloatOver();
	    Float1();
	    FloatAdd();
	    FloatSwap();
	    FloatExponential();
	    FloatNegate();
	    Float1();
	    FloatAdd();
	    FloatDivide();
	    FloatMultiply();
	}
    }
    return FloatResult(ep, nArgs, err);
}

/* PV(payments, interest, term): p * (1 - (1 + i)^-t) / i, p * t for 0 */
Boolean FunctionPV(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatOver();
	if (FloatEq0()) {
	    FloatSwap();
	    FloatDrop();
	} else {
	    FloatOver();
	    Float1();
	    FloatAdd();
	    FloatOver();
	    FloatNegate();
	    FloatExponential();
	    FloatNegate();
	    Float1();
	    FloatAdd();
	    FloatSwap();
	    FloatDrop();
	    FloatSwap();
	    FloatDivide();
	}
	FloatMultiply();
    }
    return FloatResult(ep, nArgs, err);
}

Boolean FunctionRandom(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck0Args(ep, nArgs);

    if (!err)
	FloatRandom();
    return FloatResult(ep, nArgs, err);
}

Boolean FunctionRandomN(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err)
	FloatRandomN();
    return FloatResult(ep, nArgs, err);
}

/* RATE(future, present, term): (future / present)^(1 / t) - 1 */
Boolean FunctionRate(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatInverse();
	FloatRot();
	FloatRot();
	FloatDivide();
	FloatSwap();
	FloatExponential();
	Float1();
	FloatSub();
    }
    return FloatResult(ep, nArgs, err);
}

/* ROUND(value, places): the value argument stays */
Boolean FunctionRound(EvalParameters *ep, word nArgs)
{
    word n = nArgs, places;

    if (FunctionCheckNNumericArgs(ep, n, 2) || GetByteArg(ep, &n, &places))
	return PropogateError(ep, ep->EP_error, n);
    FloatRound((byte) places);
    if (ParseFloatError(ep))
	return PropogateError(ep, ep->EP_error, n);
    return FALSE;
}

/* SLN(cost, salvage, life): (cost - salvage) / life */
Boolean FunctionSLN(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatSwap();
	FloatNegate();
	FloatRot();
	FloatAdd();
	FloatSwap();
	FloatDivide();
    }
    return FloatResult(ep, nArgs, err);
}

/* SYD(cost, salvage, life, period) */
Boolean FunctionSYD(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 4);

    if (!err) {
	FloatNegate();
	Float1();
	FloatAdd();
	FloatOver();
	FloatAdd();
	FloatSwap();
	FloatDup();
	Float1();
	FloatAdd();
	FloatMultiply();
	FloatDivide2();
	FloatDivide();
	FloatRot();
	FloatRot();
	FloatSub();
	FloatMultiply();
    }
    return FloatResult(ep, nArgs, err);
}

/* TERM(payments, interest, future): ln(1 + fv * i / p) / ln(1 + i) */
Boolean FunctionTerm(EvalParameters *ep, word nArgs)
{
    Boolean err = FunctionCheckNNonNegativeNumericArgs(ep, nArgs, 3);

    if (!err) {
	FloatRot();
	FloatDivide();
	FloatSwap();
	FloatDup();
	FloatLn1plusX();
	FloatRot();
	FloatRot();
	FloatMultiply();
	FloatLn1plusX();
	FloatSwap();
	FloatDivide();
    }
    return FloatResult(ep, nArgs, err);
}
