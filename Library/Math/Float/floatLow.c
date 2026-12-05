/*
 * floatLow.c -- after floatLow.asm: Software Floating Point Primitives
 * (conversions between the stack and integers, IEEE 32/64 numbers;
 * FloatIntFrac, FloatSign, FloatExpFrac, Float2Scale, FloatIsNoNAN2,
 * the separators of the localization, PushFPNum, FloatFSTSW).
 *
 * FloatNormalize and the mantissa shifts of the asm have no counterpart:
 * the stack holds doubles (fpstack.h).
 */
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <localize.h>
#include "floatConstant.h"
#include "../mathGlobals.h"
#endif

/* ---- integers ---- */

/* FloatWordToFloat, FloatDwordToFloat, FloatUnsignedToFloat: exact */
void _pascal FloatWordToFloat(word num)
{
    FloatPushValue((FpValue)(sword)num);    /* cwd: signed */
}

void _pascal FloatDwordToFloat(sdword num)
{
    FloatPushValue((FpValue)num);
}

void _pascal FloatUnsignedToFloat(dword num)
{
    FloatPushValue((FpValue)num);
}

/* FloatFloatToDwordNoPop: the 32 top bits of the mantissa shifted into
 * place and rounded to nearest even, as the asm.  isUnsigned: the asm's
 * carry on entry (FloatFloatToUnsigned) -- no sign and no range check of
 * 2^31..2^32.  Returns 1 ("carry set") if out of range, the result is then
 * 0x80000000. */
static int FloatToDwordNoPop(FpValue x, int isUnsigned, dword *result)
{
    FloatNum n;
    uint64_t m;
    dword v;
    int cx;

    ToFloatNum(x, &n);
    if ((n.F_exponent & 0x7fff) == 0) {
        *result = 0;
        return 0;
    }
    cx = 0x401e - (n.F_exponent & 0x7fff);
    if (cx < 0)
        goto outOfRange;
    m = ((uint64_t)n.F_mantissa_wd3 << 48) | ((uint64_t)n.F_mantissa_wd2 << 32) |
        ((uint64_t)n.F_mantissa_wd1 << 16) | n.F_mantissa_wd0;
    v = (dword)FpRoundShift(m, 32 + cx);    /* the asm drops a carry out */
    if (!isUnsigned) {
        if (n.F_exponent == 0xc01e) {       /* only exactly -2^31 is OK */
            if (v != 0x80000000u)
                goto outOfRange;
        } else if (n.F_exponent == 0x401e) {
            goto outOfRange;
        } else if (n.F_exponent & 0x8000) {
            v = 0u - v;
        }
    }
    *result = v;
    return 0;

outOfRange:
    *result = 0x80000000u;
    return 1;
}

int FpFloatToDword(dword *result)
{
    return FloatToDwordNoPop(FloatPopValue(), 0, result);
}

int FpFloatToUnsigned(dword *result)
{
    return FloatToDwordNoPop(FloatPopValue(), 1, result);
}

/* ---- IEEE 32 and 64 bit numbers ---- */

/* FloatGeos80ToIEEE32: the asm cut the mantissa (no rounding) and wrapped
 * the exponent into 8 bits */
dword FpGeos80ToIEEE32(void)
{
    FloatNum n;
    word hi, lo, e, sign;

    ToFloatNum(FloatPopValue(), &n);
    sign = (word)(n.F_exponent & 0x8000);
    e = (word)(n.F_exponent & 0x7fff);
    if (e == 0)
        return 0;
    e = (word)(((e - 0x3fff + 0x7f) & 0xff) << 7);
    hi = (word)(sign | e | ((n.F_mantissa_wd3 >> 8) & 0xff7f));
    lo = (word)(((n.F_mantissa_wd3 & 0xff) << 8) | (n.F_mantissa_wd2 >> 8));
    return ((dword)hi << 16) | lo;
}

void FpIEEE32ToGeos80(dword num)
{
    FloatNum n;
    word hi = (word)(num >> 16), lo = (word)num;
    word e;

    if (num == 0) {
        Float0();
        return;
    }
    n.F_mantissa_wd3 = (word)((hi << 8) | 0x8000 | (lo >> 8));
    n.F_mantissa_wd2 = (word)(lo << 8);
    n.F_mantissa_wd1 = n.F_mantissa_wd0 = 0;
    e = (word)((hi & 0x7f80) >> 7);
    if (e == 0)
        n.F_exponent = 0;
    else if (e == 0xff)                 /* Port32: infinity and NaN kept */
        n.F_exponent = (word)((hi & 0x8000) | 0x7fff);
    else
        n.F_exponent = (word)((hi & 0x8000) | (e - 0x7f + 0x3fff));
    FloatPushValue(FromFloatNum(&n));
}

/* FloatGeos80ToIEEE64: carry if the number is too small for 64 bits; the
 * stack holds doubles, so it never is.  Zero is stored as +0. */
int FpGeos80ToIEEE64Carry(double *num)
{
    FpValue x = FloatPopValue();
    *num = (x == 0) ? 0.0 : x;
    return 0;
}

void FpGeos80ToIEEE64(double *num)
{
    (void)FpGeos80ToIEEE64Carry(num);
}

/* FloatIEEE64ToGeos80: an exponent of 0 is zero (no denormals) */
void FpIEEE64ToGeos80(const double *num)
{
    uint64_t u = FpBits(*num);
    if (((u >> 52) & 0x7ff) == 0)
        u &= 0x8000000000000000ull;
    FloatPushValue(FpFromBits(u));
}

/* ---- scaling and splitting ---- */

/* Float2Scale: X * 2^n; the asm added n to the exponent */
void Float2Scale(int n)
{
    FloatPushValue(FpScale(FloatPopValue(), n));
}

/* FloatIntFrac: ( X -- int frac ), int truncated toward zero */
void _pascal FloatIntFrac(void)
{
    FpValue x = FloatPopValue();
    FpValue i = FpTrunc(x);
    FloatPushValue(i);
    FloatPushValue(FloatIsNoNAN1Value(x) ? x - i : x);
}

/* FloatSign: by the exponent and sign of X, X stays */
int FloatSign(void)
{
    uint64_t u = FpBits(FloatTopValue());
    if ((u & 0x7fffffffffffffffull) == 0)
        return 0;
    return (u >> 63) ? -1 : 1;
}

/* FloatSignExponent: the asm's FloatSign result in bx, the exponent word
 * of X (-0 is 0): negative, zero or positive as X */
int FloatSignExponent(void)
{
    FloatNum n;
    ToFloatNum(FloatTopValue(), &n);
    return n.F_exponent == 0x8000 ? 0 : (sword)n.F_exponent;
}

/* FloatIsNoNAN2: ( X1 X2 -- X1 X2 ) and 1, or ( X1 X2 -- X3 ) and 0 where
 * X3 is the error of the two (X1 if both are errors and X1 is positive) */
int FloatIsNoNAN2(void)
{
    FpValue x2 = FloatTopValue();
    FpValue *p1 = FpElement(2);
    FpValue x1 = p1 ? *p1 : x2;
    int bad2 = !FloatIsNoNAN1Value(x2), bad1 = !FloatIsNoNAN1Value(x1);

    if (!bad1 && !bad2)
        return 1;
    if (bad2 && !(bad1 && !fp_signbit(x1)))
        FloatSwap();                    /* keep X2 */
    FloatDrop();
    return 0;
}

/* FloatExpFrac: X scaled into [1,2); returns its unbiased exponent */
int FloatExpFrac(void)
{
    FloatNum n;
    int e;
    ToFloatNum(FloatTopValue(), &n);
    e = (n.F_exponent & 0x7fff) - 0x3fff;
    Float2Scale(-e);
    return e;
}

/* ---- localization ---- */

word FloatGetDecimalSeperator(void)
{
#ifdef FP_STANDALONE
    return '.';
#else
    LocalNumericFormat f;
    LocalGetNumericFormat(&f);
    return f.decimalSeparator;
#endif
}

word FloatGetThousandsSeperator(void)
{
#ifdef FP_STANDALONE
    return ',';
#else
    LocalNumericFormat f;
    LocalGetNumericFormat(&f);
    return f.thousandsSeparator;
#endif
}

/* PushFPNum: push a GEOS-80 constant */
void PushFPNum(const FloatNum *n)
{
    FloatPushValue(FromFloatNum(n));
}

#ifndef FP_STANDALONE
/* FloatFSTSW: the flags of the last comparison (FloatComp, ...) */
word _pascal FloatFSTSW(void)
{
    return FpGetStatus();
}
#endif
