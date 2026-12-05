/*
 * floatLow.c -- after floatLow.asm: Software Floating Point Primitives
 * (FloatNormalize, conversions between the stack and integers, IEEE 32/64
 * numbers; FloatIntFrac, FloatSign, FloatExpFrac, Float2Scale,
 * FloatIsNoNAN2, the separators of the localization, PushFPNum,
 * FloatFSTSW).
 *
 * The exponent word is 16 bits as in the asm: Float2Scale and
 * FloatNormalize wrap it as the asm's add and sub did.
 */
#include <string.h>
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <localize.h>
#include "floatConstant.h"
#include "../mathGlobals.h"
#endif

/* ---- normalization ---- */

/* FloatNormalize: shift the mantissa left until its top bit is 1; an error
 * code stays, a zero mantissa gets the exponent 0 (and loses its sign) */
void FloatNormalize(FloatNum *n)
{
    uint64_t m;
    word e;

    if (!FpIsNoNANNum(n))
        return;
    m = FpMant(n);
    if (m == 0) {
        n->F_exponent = 0;
        return;
    }
    e = n->F_exponent;
    while (!(m & 0x8000000000000000ull)) {
        m <<= 1;
        e--;
    }
    FpSetMant(n, m);
    n->F_exponent = e;
}

/* ---- integers ---- */

/* FloatDwordToFloatCommon: dx:ax into the top words of the mantissa with
 * the exponent of 2^31, then normalized */
static void DwordToFloatCommon(dword num, int isUnsigned)
{
    FloatNum n;
    word e = 0x401e;
    if (!isUnsigned && (num & 0x80000000u)) {
        num = 0u - num;
        e |= 0x8000;
    }
    n.F_exponent = e;
    n.F_mantissa_wd3 = (word)(num >> 16);
    n.F_mantissa_wd2 = (word)num;
    n.F_mantissa_wd1 = n.F_mantissa_wd0 = 0;
    FloatNormalize(&n);
    FloatPushValue(n);
}

void _pascal FloatWordToFloat(word num)
{
    DwordToFloatCommon((dword)(sdword)(sword)num, 0);   /* cwd: signed */
}

void _pascal FloatDwordToFloat(sdword num)
{
    DwordToFloatCommon((dword)num, 0);
}

void _pascal FloatUnsignedToFloat(dword num)
{
    DwordToFloatCommon(num, 1);
}

/* FloatFloatToDwordNoPop: the mantissa shifted into bx:ax with the asm's
 * rounding byte dh (dl collects the bits below it).  isUnsigned: the
 * asm's carry on entry (FloatFloatToUnsigned) -- no sign and no range
 * check of 2^31..2^32.  Returns 1 ("carry set") if out of range, the
 * result is then 0x80000000. */
static int FloatToDwordNoPop(const FloatNum *n, int isUnsigned, dword *result)
{
    word bx, ax, dx, e;
    int cx;
    byte dh, dl;

    e = (word)(n->F_exponent & 0x7fff);
    if (e == 0) {
        *result = 0;
        return 0;
    }
    cx = 0x401e - e;
    if (cx < 0)
        goto outOfRange;
    bx = n->F_mantissa_wd3;
    ax = n->F_mantissa_wd2;
    dx = n->F_mantissa_wd0;
    dl = (byte)(dx | (dx >> 8));            /* or dl, dh; xor dh, dh */
    dx = (word)(dl | n->F_mantissa_wd1);    /* or dx, wd1 */
    dh = (byte)(dx >> 8);
    dl = (byte)dx;
    if (cx >= 16) {
        dl = (byte)(dl | dh | (byte)ax);
        dh = (byte)(ax >> 8);
        ax = bx;
        bx = 0;
        cx -= 16;
    }
    if (cx >= 8) {
        dl |= dh;
        dh = (byte)ax;
        ax = (word)((ax >> 8) | (bx << 8));
        bx >>= 8;
        cx -= 8;
    }
    if (cx != 0) {
        dl |= dh;
        dh = 0;
        if (cx > 40)                        /* all of it shifted out */
            cx = 40;
        while (cx-- > 0) {                  /* clc; rcr bx; rcr ax; rcr dh */
            dh = (byte)((dh >> 1) | ((ax & 1) << 7));
            ax = (word)((ax >> 1) | ((bx & 1) << 15));
            bx >>= 1;
        }
    }
    if (dh & 0x80) {
        if ((dh & 0x7f) || dl || (ax & 1)) {
            if (++ax == 0)
                bx++;
        }
    }
    if (!isUnsigned) {
        if (n->F_exponent == 0xc01e) {      /* only exactly -2^31 is OK */
            if (ax != 0 || bx != 0x8000)
                goto outOfRange;
        } else if (n->F_exponent == 0x401e) {
            goto outOfRange;
        } else if (n->F_exponent & 0x8000) {
            *result = 0u - (((dword)bx << 16) | ax);
            return 0;
        }
    }
    *result = ((dword)bx << 16) | ax;
    return 0;

outOfRange:
    *result = 0x80000000u;
    return 1;
}

int FpFloatToDword(dword *result)
{
    FloatNum n = FloatPopValue();
    return FloatToDwordNoPop(&n, 0, result);
}

int FpFloatToUnsigned(dword *result)
{
    FloatNum n = FloatPopValue();
    return FloatToDwordNoPop(&n, 1, result);
}

/* ---- IEEE 32 and 64 bit numbers ---- */

/* FloatGeos80ToIEEE32: the asm cut the mantissa (no rounding) and wrapped
 * the exponent into 8 bits */
dword FpGeos80ToIEEE32(void)
{
    FloatNum n = FloatPopValue();
    word hi, lo, e, sign;

    sign = (word)(n.F_exponent & 0x8000);
    e = (word)(n.F_exponent & 0x7fff);
    if (e == 0)
        return 0;
    e = (word)(((e - 0x3fff + 0x7f) & 0xff) << 7);
    hi = (word)(sign | e | ((n.F_mantissa_wd3 >> 8) & 0xff7f));
    lo = (word)(((n.F_mantissa_wd3 & 0xff) << 8) | (n.F_mantissa_wd2 >> 8));
    return ((dword)hi << 16) | lo;
}

/* FloatIEEE32ToGeos80: an exponent of 0 gives the exponent 0 (the
 * mantissa keeps its bits and the integer bit) */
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
    FloatPushValue(n);
}

/* FloatGeos80ToIEEE64: pops X; the mantissa is cut to 52 bits (no
 * rounding), the exponent shifted into place without an upper limit, as
 * the asm did.  Carry (1) if the exponent is below the range of IEEE 64
 * (also for -0); *num is then not written.  +0 gives 0. */
int FpGeos80ToIEEE64Carry(double *num)
{
    FloatNum n = FloatPopValue();
    uint64_t u;
    word e = n.F_exponent;
    word ax;

    if (e == 0) {
        u = 0;
    } else {
        ax = (word)((e & 0x7fff) - 0x3c00);
        if ((sword)ax < 0)
            return 1;
        u = (FpMant(&n) >> 11) & 0x000fffffffffffffull;
        u |= (uint64_t)(word)((ax << 4) | (e & 0x8000)) << 48;
    }
    memcpy(num, &u, sizeof u);
    return 0;
}

void FpGeos80ToIEEE64(double *num)
{
    (void)FpGeos80ToIEEE64Carry(num);
}

/* FloatIEEE64ToGeos80: the mantissa shifted left 11 bits with the integer
 * bit, the exponent rebiased.  QUIRK: the asm tested the whole top word
 * (sign, exponent and 4 mantissa bits) for 0, not the exponent: only
 * then the exponent is 0 (and the mantissa has no integer bit), so -0.0
 * and small denormals become numbers of the exponent 2^-1023. */
void FpIEEE64ToGeos80(const double *num)
{
    FloatNum n;
    uint64_t u;
    word hi, e;

    memcpy(&u, num, sizeof u);
    hi = (word)(u >> 48);
    FpSetMant(&n, u << 11);
    e = (word)((hi & 0x7fff) >> 4);
    if (hi == 0) {
        n.F_exponent = 0;
    } else {
        n.F_mantissa_wd3 |= 0x8000;
        if (e == 0x7ff)                 /* Port32: infinity and NaN kept */
            n.F_exponent = (word)((hi & 0x8000) | 0x7fff);
        else
            n.F_exponent = (word)((hi & 0x8000) | (e + 0x3c00));
    }
    FloatPushValue(n);
}

/* ---- scaling and splitting ---- */

/* Float2Scale: X * 2^n; the asm added n to the exponent word */
void Float2Scale(int n)
{
    FpValue *p = FpElement(1);
    if (p)
        p->F_exponent = (word)(p->F_exponent + n);
}

/* FloatIntFrac: ( X -- int frac ), int truncated toward zero.  The
 * fraction gets the mantissa bits below the binary point and the exponent
 * of X, then it is normalized. */
static const word intmask[16] = {
    0x0000, 0x8000, 0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00,
    0xff00, 0xff80, 0xffc0, 0xffe0, 0xfff0, 0xfff8, 0xfffc, 0xfffe
};

void _pascal FloatIntFrac(void)
{
    FpValue *p = FpElement(1);
    FloatNum i, f;
    word *im[4], *fm[4];
    int k, si;

    if (!p)
        return;
    i = *p;
    f.F_mantissa_wd0 = f.F_mantissa_wd1 = 0;
    f.F_mantissa_wd2 = f.F_mantissa_wd3 = 0;
    f.F_exponent = i.F_exponent;
    im[0] = &i.F_mantissa_wd0; im[1] = &i.F_mantissa_wd1;
    im[2] = &i.F_mantissa_wd2; im[3] = &i.F_mantissa_wd3;
    fm[0] = &f.F_mantissa_wd0; fm[1] = &f.F_mantissa_wd1;
    fm[2] = &f.F_mantissa_wd2; fm[3] = &f.F_mantissa_wd3;

    si = (i.F_exponent & 0x7fff) - 0x403e;  /* bits of fraction: -si */
    if (si < 0) {
        for (k = 0; k < 4; k++) {
            si += 16;
            if (si >= 0) {                  /* the binary point is in word k */
                word mask = intmask[si];
                *fm[k] = (word)(*im[k] & ~mask);
                *im[k] &= mask;
                if (k == 3 && *im[3] == 0)
                    i.F_exponent &= 0x8000; /* zero, the sign kept */
                break;
            }
            *fm[k] = *im[k];
            *im[k] = 0;
        }
        if (k == 4)                         /* all of it is fraction */
            i.F_exponent = 0;
    }
    FloatNormalize(&f);
    *p = i;
    FloatPushValue(f);
}

/* FloatSign: by the exponent word of X (-0 is 0), X stays */
int FloatSign(void)
{
    FpValue *p = FpElement(1);
    sword e = p ? (sword)p->F_exponent : 0;
    if ((word)e == 0x8000)
        e = 0;
    return e < 0 ? -1 : e > 0 ? 1 : 0;
}

/* FloatSignExponent: the asm's FloatSign result in bx, the exponent word
 * of X (-0 is 0): negative, zero or positive as X */
int FloatSignExponent(void)
{
    FpValue *p = FpElement(1);
    word e = p ? p->F_exponent : 0;
    return e == 0x8000 ? 0 : (sword)e;
}

/* FloatIsNoNAN2: ( X1 X2 -- X1 X2 ) and 1, or ( X1 X2 -- X3 ) and 0 where
 * X3 is the error of the two (X1 if both are errors and X1 is positive) */
int FloatIsNoNAN2(void)
{
    FpValue *p2 = FpElement(1), *p1 = FpElement(2);
    int bad2, bad1;

    if (!p1 || !p2)
        return 1;
    bad2 = !FpIsNoNANNum(p2);
    bad1 = !FpIsNoNANNum(p1);
    if (!bad1 && !bad2)
        return 1;
    if (bad2 && !(bad1 && !(p1->F_exponent & 0x8000)))
        FloatSwap();                    /* keep X2 */
    FloatDrop();
    return 0;
}

/* FloatExpFrac: X scaled into [1,2); returns its unbiased exponent */
int FloatExpFrac(void)
{
    FpValue *p = FpElement(1);
    int e = p ? (sword)(word)((p->F_exponent & 0x7fff) - 0x3fff) : 0;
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
    FloatPushValue(*n);
}

#ifndef FP_STANDALONE
/* FloatFSTSW: the flags of the last comparison (FloatComp, ...) */
word _pascal FloatFSTSW(void)
{
    return FpGetStatus();
}
#endif
