/*
 * parseFunctListArgs.c -- after parseFunctListArgs.asm: the functions
 * of a list of numbers and ranges (AVG, COUNT, MAX, MIN, PRODUCT, STD,
 * STDP, SUM, VAR, VARP).
 */
#include "parseInt.h"

Boolean FunctionAvg(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_floatOp = FloatAdd;
    fe.FE_argsReq = 2;
    fe.FE_returnSingleArg = TRUE;
    fe.FE_ignoreEmpty = TRUE;
    err = ProcessListOfArgs(&fe);
    if (!err) {
	FloatWordToFloat(fe.FE_cellCount);
	FloatDivide();
	err = ParseFloatError(ep);
    }
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

/* COUNT: the numbers are not needed */
static Boolean CountCallback(FunctionEnv *fe)
{
    if (fe->FE_curArgType & ESAT_NUMBER)
	FloatDrop();
    return FALSE;
}

Boolean FunctionCount(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_routine = CountCallback;
    fe.FE_argsReq = 0;
    fe.FE_ignoreEmpty = TRUE;
    fe.FE_nonNumsOK = TRUE;
    err = CountNonEmptyInListOfArgs(&fe);
    if (!err)
	FloatWordToFloat(fe.FE_numCount);
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

/* the Float routine over the list (MAX, MIN, SUM) */
static Boolean ListOp(EvalParameters *ep, word nArgs, void (*op)(void),
		      Boolean ignoreEmpty)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_floatOp = op;
    fe.FE_argsReq = 2;
    fe.FE_returnSingleArg = TRUE;
    fe.FE_ignoreEmpty = ignoreEmpty;
    err = ProcessListOfArgs(&fe);
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

Boolean FunctionMax(EvalParameters *ep, word nArgs)
{
    return ListOp(ep, nArgs, FloatMax, TRUE);
}

Boolean FunctionMin(EvalParameters *ep, word nArgs)
{
    return ListOp(ep, nArgs, FloatMin, TRUE);
}

Boolean FunctionSum(EvalParameters *ep, word nArgs)
{
    return ListOp(ep, nArgs, FloatAdd, FALSE);
}

/* PRODUCT: of two numbers at least */
Boolean FunctionProduct(EvalParameters *ep, word nArgs)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_floatOp = FloatMultiply;
    fe.FE_argsReq = 2;
    fe.FE_ignoreEmpty = TRUE;
    err = ProcessListOfArgs(&fe);
    if (!err && fe.FE_cellCount < 2)
	err = EvalError(ep, PSEE_BAD_ARG_COUNT);
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

/*
 * The variance: FE_result1 sums the numbers, FE_result2 their squares.
 */
static Boolean VarCallback(FunctionEnv *fe)
{
    if (fe->FE_cellCount == 1) {
	FloatDup();
	FloatSqr();
    } else {
	FloatDup();
	FloatPushNumber(&fe->FE_result1);
	FloatAdd();
	FloatSwap();
	FloatSqr();
	FloatPushNumber(&fe->FE_result2);
	FloatAdd();
    }
    FloatPopNumber(&fe->FE_result2);
    FloatPopNumber(&fe->FE_result1);
    return FALSE;
}

/*
 * (n * sum(x^2) - sum(x)^2) / (n^2) or / (n * (n - 1)).  The asm's
 * carry came from its last FloatSwap: that of the sum of the squares.
 */
static Boolean FunctionVarLow(FunctionEnv *fe)
{
    EvalParameters *ep = fe->FE_ep;
    Boolean err;

    fe->FE_routine = VarCallback;
    fe->FE_argsReq = 1;
    fe->FE_ignoreEmpty = TRUE;
    if (ProcessListOfArgs(fe))
	return TRUE;
    if (fe->FE_cellCount < 2)
	return EvalError(ep, PSEE_BAD_ARG_COUNT);
    FloatPushNumber(&fe->FE_result1);
    FloatPushNumber(&fe->FE_result2);
    FloatWordToFloat(fe->FE_cellCount);
    FloatOver();
    FloatOver();
    FloatMultiply();
    FloatPick(4);
    FloatSqr();
    FloatSub();
    FloatSwap();
    if (fe->FE_miscFlag & VF_FOR_ENTIRE_POPULATION) {
	FloatSqr();
    } else {
	FloatDup();
	FloatSqr();
	FloatSwap();
	FloatSub();
    }
    FloatDivide();
    FloatRot();
    FloatDrop();
    FloatSwap();
    err = ParseFloatError(ep);
    FloatDrop();
    return err;
}

/* the square root, of 0 for a negative number */
static void SqrtOrZero(void)
{
    FloatDup();
    if (FloatLt0()) {
	FloatDrop();
	Float0();
    }
    FloatSqrt();
}

static Boolean VarFunction(EvalParameters *ep, word nArgs, byte flags,
			   Boolean sqrt)
{
    FunctionEnv fe;
    Boolean err;

    InitFunctionEnv(&fe, ep, nArgs);
    fe.FE_miscFlag = flags;
    err = FunctionVarLow(&fe);
    if (!err && sqrt) {
	SqrtOrZero();
	err = ParseFloatError(ep);
    }
    return FunctionCleanUpNumOpWithFunctionEnv(&fe, err);
}

Boolean FunctionStd(EvalParameters *ep, word nArgs)
{
    return VarFunction(ep, nArgs, 0, TRUE);
}

Boolean FunctionStdP(EvalParameters *ep, word nArgs)
{
    return VarFunction(ep, nArgs, VF_FOR_ENTIRE_POPULATION, TRUE);
}

Boolean FunctionVar(EvalParameters *ep, word nArgs)
{
    return VarFunction(ep, nArgs, 0, FALSE);
}

Boolean FunctionVarP(EvalParameters *ep, word nArgs)
{
    return VarFunction(ep, nArgs, VF_FOR_ENTIRE_POPULATION, FALSE);
}
