/*
 * parseFunctSingleArgs.c -- after parseFunctSingleArgs.asm: the
 * functions of one number argument.
 */
#include "parseInt.h"

/* the Float routine on the number argument */
static Boolean SingleArg(EvalParameters *ep, word nArgs, void (*op)(void))
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err) {
	op();
	err = ParseFloatError(ep);
    }
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

/* the number times the constant */
static Boolean MultiplyBy(EvalParameters *ep, word nArgs, FloatNum *k)
{
    Boolean err = FunctionCheck1NumericArg(ep, nArgs);

    if (!err) {
	FloatPushNumber(k);
	FloatMultiply();
	err = ParseFloatError(ep);
    }
    return FunctionCleanUpNumOp(ep, nArgs, err);
}

/* 180 / pi and pi / 180 */
static FloatNum toDegreesValue = { 0xbdc3, 0x1e0f, 0xe0d3, 0xe52e, 0x4004 };
static FloatNum toRadiansValue = { 0xc8ae, 0x94e9, 0x3512, 0x8efa, 0x3ff9 };

Boolean FunctionDegrees(EvalParameters *ep, word nArgs)
{
    return MultiplyBy(ep, nArgs, &toDegreesValue);
}

Boolean FunctionRadians(EvalParameters *ep, word nArgs)
{
    return MultiplyBy(ep, nArgs, &toRadiansValue);
}

#define SINGLE_ARG_FUNCTION(name, op) \
Boolean name(EvalParameters *ep, word nArgs) \
{ \
    return SingleArg(ep, nArgs, op); \
}

SINGLE_ARG_FUNCTION(FunctionAbs, FloatAbs)
SINGLE_ARG_FUNCTION(FunctionACos, FloatArcCos)
SINGLE_ARG_FUNCTION(FunctionACosh, FloatArcCosh)
SINGLE_ARG_FUNCTION(FunctionASin, FloatArcSin)
SINGLE_ARG_FUNCTION(FunctionASinh, FloatArcSinh)
SINGLE_ARG_FUNCTION(FunctionATan, FloatArcTan)
SINGLE_ARG_FUNCTION(FunctionATanh, FloatArcTanh)
SINGLE_ARG_FUNCTION(FunctionCos, FloatCos)
SINGLE_ARG_FUNCTION(FunctionCosh, FloatCosh)
SINGLE_ARG_FUNCTION(FunctionExp, FloatExp)
SINGLE_ARG_FUNCTION(FunctionInt, FloatInt)
SINGLE_ARG_FUNCTION(FunctionLn, FloatLn)
SINGLE_ARG_FUNCTION(FunctionLog, FloatLog)
SINGLE_ARG_FUNCTION(FunctionSin, FloatSin)
SINGLE_ARG_FUNCTION(FunctionSinh, FloatSinh)
SINGLE_ARG_FUNCTION(FunctionSqrt, FloatSqrt)
SINGLE_ARG_FUNCTION(FunctionTan, FloatTan)
SINGLE_ARG_FUNCTION(FunctionTanh, FloatTanh)
SINGLE_ARG_FUNCTION(FunctionTrunc, FloatTrunc)
