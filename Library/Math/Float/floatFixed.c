/*
 * floatFixed.c -- after floatFixed.asm: Floating point code that belongs
 * in fixed resources (push and pop of GEOS-80 numbers, comparisons,
 * FloatDup, FloatPick, FloatAbs, FloatDrop, FloatIsNoNAN1,
 * FloatIsInfinity, the stack pointer).
 *
 * The asm had near routines and far ones (FloatPushNumberFar, ...) that
 * lock the stack around them; with the stack dereferenced on every access
 * (floatStack.c) they are one routine with the C interface of math.h.
 */
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <ec.h>
#include "floatConstant.h"
#include "../mathGlobals.h"
#endif

/* FloatPushNumber, FloatPopNumber: 0, or -1 if the stack overflows or
 * underflows (the asm's carry) */
word _pascal FloatPushNumber(FloatNum *number)
{
    return FloatPushValue(FromFloatNum(number)) ? 0 : (word)-1;
}

word _pascal FloatPopNumber(FloatNum *number)
{
    if (FpDepth() == 0) {
#ifndef FP_STANDALONE
        EC_ERROR(FLOAT_STACK_UNDERFLOW);
#endif
        return (word)-1;
    }
    ToFloatNum(FloatPopValue(), number);
    return 0;
}

/* FpCompare: cmp x1, x2 as FloatCompPtr: on the GEOS-80 sign, exponent
 * and mantissa, so errors (NaN) and infinities compare too */
int FpCompare(FpValue x1, FpValue x2)
{
    FloatNum a, b;
    uint64_t ma, mb;
    word ea, eb;

    ToFloatNum(x1, &a);
    ToFloatNum(x2, &b);
    if (((a.F_exponent | b.F_exponent) & 0x7fff) == 0)
        return 0;                       /* both zero */
    if ((a.F_exponent ^ b.F_exponent) & 0x8000)
        return (a.F_exponent & 0x8000) ? -1 : 1;
    ea = (word)(a.F_exponent & 0x7fff);
    eb = (word)(b.F_exponent & 0x7fff);
    ma = ((uint64_t)a.F_mantissa_wd3 << 48) | ((uint64_t)a.F_mantissa_wd2 << 32) |
         ((uint64_t)a.F_mantissa_wd1 << 16) | a.F_mantissa_wd0;
    mb = ((uint64_t)b.F_mantissa_wd3 << 48) | ((uint64_t)b.F_mantissa_wd2 << 32) |
         ((uint64_t)b.F_mantissa_wd1 << 16) | b.F_mantissa_wd0;
    {
        int r = (ea != eb) ? (ea > eb ? 1 : -1)
              : (ma != mb) ? (ma > mb ? 1 : -1) : 0;
        return (a.F_exponent & 0x8000) ? -r : r;
    }
}

/* the flags of cmp as lahf left them in FSV_status (FloatFSTSW):
 * less 0x97, equal 0x46, greater 0x02 in the high byte */
static sword CompResult(int r)
{
    FpSetStatus((word)((r < 0 ? 0x97 : r == 0 ? 0x46 : 0x02) << 8));
    return (sword)r;
}

/* FloatComp: ( X1 X2 -- X1 X2 ); -1, 0, 1 as cmp X1, X2 */
sword _pascal FloatComp(void)
{
    FpValue *x1 = FpElement(2);
#ifndef FP_STANDALONE
    EC_ERROR_IF(!x1, FLOAT_INSUFFICIENT_ARGUMENTS_ON_STACK);
#endif
    if (!x1)
        return 0;
    return CompResult(FpCompare(*x1, FloatTopValue()));
}

/* FloatCompAndDrop: ( X1 X2 -- ) */
sword _pascal FloatCompAndDrop(void)
{
    sword r = FloatComp();
    FloatDrop();
    FloatDrop();
    return r;
}

/* FloatCompESDI: cmp *number, X; X stays */
sword _pascal FloatCompESDI(FloatNum *number)
{
    return CompResult(FpCompare(FromFloatNum(number), FloatTopValue()));
}

void _pascal FloatDup(void)
{
    FloatPick(1);
}

/* FloatPick: ( X1 .. XN -- X1 .. XN X1 ), N = 1 is the top */
void _pascal FloatPick(word num)
{
    FpValue *p = FpElement(num);
#ifndef FP_STANDALONE
    EC_ERROR_IF(!p, FLOAT_INSUFFICIENT_ARGUMENTS_ON_STACK);
#endif
    if (p)
        FloatPushValue(*p);
}

void _pascal FloatDrop(void)
{
    (void)FloatPopValue();
}

void _pascal FloatAbs(void)
{
    FpValue *p = FpElement(1);
    if (p)
        *p = FpAbs(*p);
}

/* FloatIsNoNAN1: 1 if the top is no error code (exponent != 7fff) */
int FloatIsNoNAN1(void)
{
    return FloatIsNoNAN1Value(FloatTopValue());
}

/* FloatIsInfinity: 1 if the top is +/- infinity; *signChar '+' or '-' */
int FloatIsInfinity(char *signChar)
{
    FloatNum n;
    ToFloatNum(FloatTopValue(), &n);
    *signChar = (n.F_exponent & 0x8000) ? '-' : '+';
    return (n.F_exponent & 0x7fff) == 0x7fff && n.F_mantissa_wd3 == 0x8000 &&
           n.F_mantissa_wd2 == 0 && n.F_mantissa_wd1 == 0 && n.F_mantissa_wd0 == 0;
}

/* FloatDepth, FloatGetStackPointer: the numbers on the stack */
word _pascal FloatDepth(void)
{
    return (word)FpDepth();
}

#ifndef FP_STANDALONE
int _pascal FloatGetStackPointer(void)
{
    return FpDepth();
}

/* FloatSetStackPointer: drop numbers down to newValue; the asm returned
 * the carry if newValue is above the top (it cannot push) */
void _pascal FloatSetStackPointer(word newValue)
{
    if (newValue <= FpDepth())
        FloatIncSP(FpDepth() - newValue);
}
#endif

#ifndef FP_STANDALONE
/* FloatCompPtr: cmp *esdi, *dssi (the asm's registers), for the hardware
 * libraries; neither is on the stack */
sword _pascal FloatCompPtr(FloatNum *dssi, FloatNum *esdi)
{
    return CompResult(FpCompare(FromFloatNum(esdi), FromFloatNum(dssi)));
}
#endif
