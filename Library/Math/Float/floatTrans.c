/*
 * floatTrans.c -- after floatTrans.asm: Transcendental Functions.
 *
 * The asm builds them from the stack primitives: rational approximations
 * of Hart et al. "Computer Approximations" (their numbers in the comments)
 * with the GEOS-80 coefficient tables of the asm, range reduction by the
 * exponent (FloatExpFrac, Float2Scale) and Newton's method for the square
 * root.  The translation keeps the order of the operations; the
 * arithmetic is double (fpstack.h).  No host math library.
 */
#include "fpstack.h"

/* ---- constants ---- */

static const FloatNum tableLg10  = {0x8afe, 0xcd1b, 0x784b, 0xd49a, 0x4000};
static const FloatNum tableLn2   = {0x79ab, 0xd1cf, 0x17f7, 0xb172, 0x3ffe};
static const FloatNum tableLn10  = {0xac16, 0xaaa8, 0x8ddd, 0x935d, 0x4000};
static const FloatNum tablePi    = {0xc235, 0x2168, 0xdaa2, 0xc90f, 0x4000};
static const FloatNum tableSqrt2 = {0x6484, 0xf9de, 0xf333, 0xb504, 0x3fff};

void _pascal FloatLg10(void)  { PushFPNum(&tableLg10); }
void _pascal FloatLn2(void)   { PushFPNum(&tableLn2); }
void _pascal FloatLn10(void)  { PushFPNum(&tableLn10); }
void _pascal FloatPi(void)    { PushFPNum(&tablePi); }
void _pascal FloatSqrt2(void) { PushFPNum(&tableSqrt2); }

void _pascal FloatPiDiv2(void)
{
    FloatPi();
    FloatDivide2();
}

/* ---- the steps of the polynomials (FloatPushAddOverMult, ...) ---- */

static const FloatNum *PushOverMult(const FloatNum *t)
{
    PushFPNum(t);
    FloatOver();
    FloatMultiply();
    return t + 1;
}

static const FloatNum *PushAddOverMult(const FloatNum *t)
{
    PushFPNum(t);
    FloatAdd();
    FloatOver();
    FloatMultiply();
    return t + 1;
}

static const FloatNum *PushAddMult(const FloatNum *t)
{
    PushFPNum(t);
    FloatAdd();
    FloatMultiply();
    return t + 1;
}

static const FloatNum *PushAdd(const FloatNum *t)
{
    PushFPNum(t);
    FloatAdd();
    return t + 1;
}

/* ---- square ---- */

void _pascal FloatSqr(void)
{
    FloatDup();
    FloatMultiply();
}

/* FloatSqrt: scale into [0.5, 2), five Newton steps from 1, scale back */
void _pascal FloatSqrt(void)
{
    int e, i;
    if (!FloatIsNoNAN1())
        return;
    FloatDup();
    if (FloatLt0()) {
        FloatDrop();
        FloatErr();
        return;
    }
    if (FloatSign() == 0)
        return;
    e = FloatExpFrac();
    if (e & 1) {                        /* sar: e = floor(e / 2) */
        e >>= 1;
        Float2Scale(-1);
        e++;
    } else {
        e >>= 1;
    }
    Float1();
    for (i = 0; i < 5; i++) {
        FloatOver();
        FloatOver();
        FloatDivide();
        FloatAdd();
        FloatDivide2();
    }
    FloatSwap();
    FloatDrop();
    Float2Scale(e);
}

/* ---- logarithms ---- */

/* Approximation 2705: ln(1+X) for 1/2^.5 <= 1+X <= 2^.5 */
static const FloatNum tableLn1plusX[7] = {
    {0x6545, 0x4798, 0xc390, 0xd798, 0x3ffd},
    {0xb117, 0x9240, 0xfb68, 0x9a33, 0xc002},
    {0x21c5, 0x8999, 0x8923, 0xf7a8, 0x4003},
    {0x8e1c, 0x6c10, 0x8104, 0xc01c, 0xc003},
    {0x5793, 0x6155, 0xe70f, 0x8e93, 0xc002},
    {0x6b73, 0x2c24, 0x04bd, 0x9bd9, 0x4003},
    {0x8e03, 0x6c10, 0x8104, 0xc01c, 0xc002},
};

static void FloatDoLn1plusX(void)
{
    const FloatNum *t = tableLn1plusX;
    FloatDup();
    Float2();
    FloatAdd();
    FloatDivide();
    FloatDup();
    FloatDup();
    FloatMultiply();
    FloatDup();
    t = PushOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    t = PushAdd(t);
    FloatSwap();
    FloatDup();
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
    FloatDivide();
    FloatMultiply();
}

void _pascal FloatLn1plusX(void)
{
    int neg, n;
    if (!FloatIsNoNAN1())
        return;
    FloatDup();
    FloatMinus1();
    if (FloatCompAndDrop() <= 0) {      /* X <= -1 */
        FloatDrop();
        FloatErr();
        return;
    }
    neg = FloatSign() < 0;
    if (neg) {                          /* X -> -X / (X + 1) */
        FloatDup();
        Float1();
        FloatAdd();
        FloatDivide();
        FloatNegate();
    }
    FloatDup();
    Float1();
    FloatAdd();
    n = FloatExpFrac();
    FloatDup();
    FloatSqrt2();
    if (FloatCompAndDrop() > 0) {
        n++;
        FloatDivide2();
    }
    if (n) {                            /* X not small: use 1+X */
        Float1();
        FloatSub();
        FloatSwap();
    }
    FloatDrop();
    FloatDoLn1plusX();
    FloatWordToFloat((word)n);
    FloatLn2();
    FloatMultiply();
    FloatAdd();
    if (neg)
        FloatNegate();
}

static void FloatDoLn(void)
{
    int n = FloatExpFrac();
    FloatDup();
    FloatSqrt2();
    if (FloatCompAndDrop() > 0) {
        FloatDivide2();
        n++;
    }
    Float1();
    FloatSub();
    FloatDoLn1plusX();
    FloatWordToFloat((word)n);
    FloatLn2();
    FloatMultiply();
    FloatAdd();
}

void _pascal FloatLn(void)
{
    if (!FloatIsNoNAN1())
        return;
    if (FloatSign() <= 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    FloatDoLn();
}

/* FloatLog: log10 X = ln X / ln 10.
 * Port32: the stack holds doubles, so ln X / ln 10 may come out a few
 * units in the last place below an integer n where the asm's 64-bit
 * mantissa gave n (log 1000 = 2.9999999999999996): callers take the
 * integer part as the decimal exponent (FloatFloatToAscii).  A result that
 * close to n is set by comparing X with 10^n: n if X >= 10^n, else just
 * below n. */
#define LOG_SNAP_ULPS 16

void _pascal FloatLog(void)
{
    FpValue x, r, p, n, d, ulp;

    if (!FloatIsNoNAN1())
        return;
    x = FloatTopValue();
    FloatLn();
    if (!FloatIsNoNAN1())
        return;
    FloatLn10();
    FloatDivide();
    r = FloatTopValue();
    n = (FpValue)(sdword)(r < 0 ? r - 0.5 : r + 0.5);
    d = r - n;
    if (d < 0)
        d = -d;
    ulp = n < 0 ? -n : n;
    ulp = FpScale(ulp < 1 ? 1 : ulp, -52) * LOG_SNAP_ULPS;
    if (r > 4932 || r < -4932 || d > ulp)
        return;
    Float10ToTheX((sword)n);
    p = FloatPopValue();
    if (x >= p && r < n)
        r = n;
    else if (x < p && r >= n)
        r = n == 0 ? FpFromBits(0x8000000000000001ull) :
            FpFromBits(n > 0 ? FpBits(n) - 1 : FpBits(n) + 1);
    else
        return;
    FloatDrop();
    FloatPushValue(r);
}

/* FloatLg: the exponent of X (log2, integer part) */
void _pascal FloatLg(void)
{
    int n;
    if (FloatSign() < 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    n = FloatExpFrac();
    FloatDrop();
    FloatWordToFloat((word)n);
}

/* ---- exponentials ---- */

static void FloatMaxExpArg(void)
{
    FloatLn2();
    Float16384();
    FloatMultiply();
}

static void FloatMinExpArg(void)
{
    FloatLn2();
    FloatMinus16382();
    FloatMultiply();
}

/* Approximation 1324: 2^X - 1 for |X| <= 1/2, as (2^X - 1)/(2^X + 1) */
static const FloatNum tableExpBC[6] = {
    {0x1898, 0xf405, 0x06fc, 0xf274, 0x4004},
    {0xad08, 0x14e1, 0x3d54, 0xec9b, 0x400d},
    {0x5faf, 0xc3a3, 0xd84a, 0xfdf0, 0x4013},
    {0x776f, 0x387b, 0x108b, 0xdaa7, 0x4009},
    {0xe85c, 0x9b7b, 0xb182, 0xa003, 0x4011},
    {0x837e, 0xe709, 0xf814, 0xb72d, 0x4015},
};

static void FloatExpBC(void)
{
    const FloatNum *t = tableExpBC;
    if (!FloatIsNoNAN1())
        return;
    FloatDup();
    FloatDup();
    FloatMultiply();
    FloatDup();
    t = PushOverMult(t);
    t = PushAddMult(t);
    t = PushAdd(t);
    FloatSwap();
    FloatDup();
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
    FloatDivide();
    FloatMultiply();
    FloatDup();
    FloatNegate();
    Float1();
    FloatAdd();
    FloatDivide();
    FloatMultiply2();
}

/* FloatDoExp: ( X -- 2^XF - 1 ), returns N with e^X = 2^N * 2^XF */
static int FloatDoExp(void)
{
    int inverse = 0, n;
    dword d;
    FloatLn2();
    FloatDivide();
    FloatIntFrac();
    FloatSwap();
    (void)FpFloatToDword(&d);
    n = (sword)(word)d;
    FloatDup();
    if (FloatSign() < 0) {
        FloatDrop();
        FloatDup();
        FloatMinusPoint5();
        if (FloatCompAndDrop() < 0) {   /* frac < -.5 */
            Float1();
            FloatAdd();
            n--;
        } else {
            FloatAbs();
            inverse = 1;
        }
    } else {
        FloatDrop();
        FloatDup();
        FloatPoint5();
        if (FloatCompAndDrop() > 0) {   /* frac > .5 */
            Float1();
            FloatSub();
            FloatAbs();
            n++;
            inverse = 1;
        }
    }
    FloatExpBC();
    if (inverse) {                      /* 2^-x - 1 = -(y / (y + 1)) */
        FloatDup();
        Float1();
        FloatAdd();
        FloatDivide();
        FloatNegate();
    }
    return n;
}

void _pascal FloatExp(void)
{
    if (!FloatIsNoNAN1())
        return;
    FloatDup();
    FloatMinExpArg();
    if (FloatCompAndDrop() <= 0) {
        FloatDrop();
        Float0();
        return;
    }
    FloatDup();
    FloatMaxExpArg();
    if (FloatCompAndDrop() >= 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    if (FloatSign() == 0) {
        FloatDrop();
        Float1();
        return;
    }
    {
        int n = FloatDoExp();
        Float1();
        FloatAdd();
        Float2Scale(n);
    }
}

/* FloatExponential: X1 ^ X2 */
void _pascal FloatExponential(void)
{
    int s;
    if (!FloatIsNoNAN2())
        return;
    FloatOver();
    s = FloatSign();
    FloatDrop();
    if (s == 0) {                       /* X1 = 0 */
        if (FloatSign() == 0) {         /* 0 ^ 0 */
            FloatDrop();
            FloatDrop();
            FloatErr();
            return;
        }
        FloatDrop();                    /* 0 ^ X2 = 0 */
        return;
    }
    if (s > 0) {
        FloatSwap();
        FloatLn();
        FloatMultiply();
        FloatExp();
        return;
    }
    /* X1 < 0: only for an integer X2 */
    FloatIntFrac();
    if (!FloatEq0()) {
        FloatDrop();
        FloatDrop();
        FloatErr();
        return;
    }
    {
        dword d;
        int odd;
        FloatDup();
        (void)FpFloatToDword(&d);
        odd = (int)(d & 1);
        FloatSwap();
        FloatAbs();
        FloatLn();
        FloatMultiply();
        FloatExp();
        if (odd)
            FloatNegate();
    }
}

/* ---- trigonometry ---- */

/* Approximation 3043: sin(X * pi/2) for 0 <= X <= 1/2 (in eighths) */
static const FloatNum tableDoSin[7] = {
    {0x1331, 0x6e5c, 0x69c3, 0xf1f7, 0x3fd9},
    {0x0b8e, 0xd80a, 0x31cc, 0xf180, 0xbfe1},
    {0xc0a7, 0x18f7, 0x17e5, 0xa83c, 0x3fe9},
    {0xcff5, 0x6a97, 0x6671, 0x9969, 0xbff0},
    {0xf9f3, 0xac37, 0xe33b, 0xa335, 0x3ff6},
    {0x04f8, 0x2df2, 0xe731, 0xa55d, 0xbffb},
    {0xc205, 0x2168, 0xdaa2, 0xc90f, 0x3ffe},
};

static void FloatDoSin(void)
{
    const FloatNum *t = tableDoSin;
    int i;
    FloatDup();
    FloatDup();
    FloatMultiply();
    t = PushOverMult(t);
    for (i = 0; i < 4; i++)
        t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAddMult(t);
}

/* Approximation 3824: cos */
static const FloatNum tableDoCos[8] = {
    {0xd503, 0xac0a, 0x35cc, 0xd92c, 0xbfd5},
    {0x05d8, 0x8a6f, 0x0aea, 0xfce6, 0x3fdd},
    {0xb176, 0xa400, 0xf61e, 0xd368, 0xbfe5},
    {0x1e31, 0x81f9, 0x8341, 0xf0fa, 0x3fec},
    {0xde9d, 0xe46a, 0xe3f1, 0xaae9, 0xbff3},
    {0x4e2f, 0xdad5, 0xf840, 0x81e0, 0x3ff9},
    {0xf230, 0xf22e, 0xe64d, 0x9de9, 0xbffd},
    {0xffff, 0xffff, 0xffff, 0xffff, 0x3ffe},
};

static void FloatDoCos(void)
{
    const FloatNum *t = tableDoCos;
    int i;
    FloatDup();
    FloatMultiply();
    t = PushOverMult(t);
    for (i = 0; i < 5; i++)
        t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
}

/* 1 - X */
static void OneMinus(void)
{
    FloatNegate();
    Float1();
    FloatAdd();
}

/* FloatComputeSin: sin(2 pi X) for -1 < X < 1, by eighths of the circle */
static void FloatComputeSin(void)
{
    int neg = FloatSign() < 0;
    int negate;
    dword d;
    FloatAbs();
    Float2Scale(3);
    FloatIntFrac();
    FloatSwap();
    (void)FpFloatToDword(&d);
    switch ((word)d) {
    case 0:  FloatDoSin(); negate = 0; break;
    case 1:  OneMinus(); FloatDoCos(); negate = 0; break;
    case 2:  FloatDoCos(); negate = 0; break;
    case 3:  OneMinus(); FloatDoSin(); negate = 0; break;
    case 4:  FloatDoSin(); negate = 1; break;
    case 5:  OneMinus(); FloatDoCos(); negate = 1; break;
    case 6:  FloatDoCos(); negate = 1; break;
    default: OneMinus(); FloatDoSin(); negate = 1; break;
    }
    if (negate ? !neg : neg)
        FloatNegate();
}

void _pascal FloatSin(void)
{
    if (!FloatIsNoNAN1())
        return;
    FloatPi();
    FloatMultiply2();
    FloatDivide();
    FloatIntFrac();
    FloatSwap();
    FloatDrop();
    FloatComputeSin();
}

void _pascal FloatCos(void)
{
    FloatPiDiv2();
    FloatAdd();
    FloatSin();
}

/* tan(X * pi/4) for 0 <= X <= 1 */
static const FloatNum tableDoTan[8] = {
    {0x35d9, 0xaffa, 0xc16a, 0x8e0b, 0x3ff0},
    {0x64b6, 0xeac2, 0x1579, 0x8c30, 0x3ffa},
    {0x3d5f, 0x0dec, 0x1599, 0xf81c, 0xc002},
    {0x5644, 0x792b, 0x11a0, 0x83ff, 0x4009},
    {0x8215, 0xd6c1, 0xcf82, 0xcc30, 0xc00c},
    {0xe770, 0x0328, 0xd958, 0x9b80, 0xc006},
    {0xcc1d, 0x8f8d, 0x02ca, 0x94ee, 0x400b},
    {0xa1b9, 0x97bf, 0xe79f, 0x81fd, 0xc00d},
};

static void FloatDoTan(void)
{
    const FloatNum *t = tableDoTan;
    FloatDup();
    FloatDup();
    FloatMultiply();
    FloatDup();
    t = PushOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    t = PushAdd(t);
    FloatSwap();
    FloatDup();
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
    FloatDivide();
    FloatMultiply();
}

/* FloatComputeTan: tan(pi X) for -1 < X < 1, by quarters */
static void FloatComputeTan(void)
{
    int neg = FloatSign() < 0;
    dword d;
    FloatAbs();
    Float2Scale(2);
    FloatIntFrac();
    FloatSwap();
    (void)FpFloatToDword(&d);
    switch ((word)d) {
    case 0:
        FloatDoTan();
        break;
    case 1:
        OneMinus();
        FloatDoTan();
        FloatInverse();
        break;
    case 2:
        if (FloatSign() == 0) {         /* tan(pi/2) */
            FloatDrop();
            FloatErr();
            break;
        }
        FloatDoTan();
        FloatInverse();
        neg = !neg;
        break;
    case 3:
        OneMinus();
        FloatDoTan();
        neg = !neg;
        break;
    default:
        break;
    }
    if (neg)
        FloatNegate();
}

void _pascal FloatTan(void)
{
    if (!FloatIsNoNAN1())
        return;
    FloatPi();
    FloatDivide();
    FloatIntFrac();
    FloatSwap();
    FloatDrop();
    FloatComputeTan();
}

/* arcsin X for 0 <= X <= 1/2 */
static const FloatNum tableDoArcSin[10] = {
    {0x1a9d, 0xbf23, 0x3692, 0x9098, 0xc004},
    {0x8af2, 0x0dd8, 0x3255, 0xf98b, 0x4007},
    {0x1a87, 0x3a84, 0x3076, 0xedf8, 0xc009},
    {0x3404, 0xaed4, 0xe091, 0xa91d, 0x400a},
    {0xb16c, 0xee6a, 0x6a7e, 0xa05a, 0xc009},
    {0x5dcb, 0x1d37, 0xa7cc, 0x96d2, 0xc005},
    {0x33f5, 0xf4c3, 0x6316, 0xb3ef, 0x4008},
    {0x054c, 0x3e26, 0x7eb3, 0x8f62, 0xc00a},
    {0x65a7, 0xed5d, 0xbec6, 0xb67a, 0x400a},
    {0xb1a5, 0xee6a, 0x6a7e, 0xa05a, 0xc009},
};

static void FloatDoArcSin(void)
{
    const FloatNum *t = tableDoArcSin;
    FloatDup();
    FloatDup();
    FloatMultiply();
    FloatDup();
    t = PushOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    t = PushAdd(t);
    FloatSwap();
    FloatDup();
    t = PushAddOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
    FloatDivide();
    FloatMultiply();
}

void _pascal FloatArcSin(void)
{
    int neg;
    if (!FloatIsNoNAN1())
        return;
    neg = FloatSign() < 0;
    FloatAbs();
    FloatDup();
    Float1();
    if (FloatCompAndDrop() > 0) {       /* |X| > 1 */
        FloatDrop();
        FloatErr();
        return;
    }
    FloatDup();
    FloatPoint5();
    if (FloatCompAndDrop() > 0) {       /* pi/2 - 2 arcsin(sqrt((1-X)/2)) */
        OneMinus();
        FloatDivide2();
        FloatSqrt();
        FloatDoArcSin();
        FloatMultiply2();
        FloatNegate();
        FloatPiDiv2();
        FloatAdd();
    } else {
        FloatDoArcSin();
    }
    if (neg)
        FloatNegate();
}

void _pascal FloatArcCos(void)
{
    FloatArcSin();
    FloatNegate();
    FloatPiDiv2();
    FloatAdd();
}

/* arctan X for 0 <= X <= 1 */
static const FloatNum tableDoArcTan[13] = {
    {0x2380, 0x82ab, 0xc71c, 0xc7f0, 0x3ffb},
    {0xfc5b, 0x93fb, 0x90a0, 0xb527, 0x4002},
    {0x2d73, 0xcda0, 0x468b, 0xc094, 0x4006},
    {0xb21f, 0x6049, 0x215d, 0x8b44, 0x4009},
    {0xc460, 0xd077, 0x8466, 0xac9b, 0x400a},
    {0xa713, 0x2afd, 0x318b, 0xbd71, 0x400a},
    {0xbb9f, 0x3b21, 0xe770, 0x9737, 0x4009},
    {0x2742, 0x35ed, 0xe9d9, 0x9fab, 0x4004},
    {0x04c4, 0x3e2e, 0x2bb6, 0xd389, 0x4007},
    {0x80f5, 0xbf1f, 0x35fa, 0xe3b3, 0x4009},
    {0xe6ab, 0x2081, 0xb824, 0xe508, 0x400a},
    {0x6055, 0x34d8, 0x2d73, 0xd6a5, 0x400a},
    {0xbbdf, 0x3b21, 0xe770, 0x9737, 0x4009},
};

static void FloatDoArcTan(void)
{
    const FloatNum *t = tableDoArcTan;
    int i;
    FloatDup();
    FloatDup();
    FloatMultiply();
    FloatDup();
    t = PushOverMult(t);
    for (i = 0; i < 4; i++)
        t = PushAddOverMult(t);
    t = PushAddMult(t);
    t = PushAdd(t);
    FloatSwap();
    FloatDup();
    for (i = 0; i < 4; i++)
        t = PushAddOverMult(t);
    t = PushAddMult(t);
    (void)PushAdd(t);
    FloatDivide();
    FloatMultiply();
}

void _pascal FloatArcTan(void)
{
    int neg;
    if (!FloatIsNoNAN1())
        return;
    neg = FloatSign() < 0;
    FloatAbs();
    FloatDup();
    Float1();
    if (FloatCompAndDrop() > 0) {       /* pi/2 - arctan(1/X) */
        FloatInverse();
        FloatDoArcTan();
        FloatNegate();
        FloatPiDiv2();
        FloatAdd();
    } else {
        FloatDoArcTan();
    }
    if (neg)
        FloatNegate();
}

/* FloatArcTan2: ( X Y -- angle ), the angle of the point (X, Y) */
void _pascal FloatArcTan2(void)
{
    int sx, sy;
    if (!FloatIsNoNAN2())
        return;
    sy = FloatSign();
    if (sy == 0) {                      /* Y = 0 */
        FloatDrop();
        sx = FloatSign();
        FloatDrop();
        if (sx == 0)
            FloatErr();
        else if (sx > 0)
            Float0();
        else
            FloatPi();
        return;
    }
    FloatSwap();
    sx = FloatSign();
    if (sx == 0) {                      /* X = 0 */
        FloatDrop();
        FloatDrop();
        FloatPiDiv2();
        if (sy < 0)
            FloatNegate();
        return;
    }
    FloatDivide();                      /* Y / X */
    FloatArcTan();
    if (sx > 0)
        return;
    FloatPi();
    if (sy >= 0)
        FloatAdd();
    else
        FloatSub();
}

/* ---- hyperbolic functions ---- */

void _pascal FloatCosh(void)
{
    FloatDup();
    FloatExp();
    FloatSwap();
    FloatNegate();
    FloatExp();
    FloatAdd();
    FloatDivide2();
}

void _pascal FloatSinh(void)
{
    FloatDup();
    FloatExp();
    FloatSwap();
    FloatNegate();
    FloatExp();
    FloatSub();
    FloatDivide2();
}

void _pascal FloatTanh(void)
{
    FloatDup();
    FloatExp();
    FloatSwap();
    FloatNegate();
    FloatExp();
    FloatOver();
    FloatOver();
    FloatSub();
    FloatRot();
    FloatRot();
    FloatAdd();
    FloatDivide();
}

void _pascal FloatArcCosh(void)
{
    FloatDup();
    Float1();
    if (FloatCompAndDrop() < 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    FloatDup();
    FloatSqr();
    Float1();
    FloatSub();
    FloatSqrt();
    FloatAdd();
    FloatLn();
}

void _pascal FloatArcSinh(void)
{
    FloatDup();
    FloatSqr();
    Float1();
    FloatAdd();
    FloatSqrt();
    FloatAdd();
    FloatLn();
}

void _pascal FloatArcTanh(void)
{
    FloatDup();
    FloatSqr();
    Float1();
    if (FloatCompAndDrop() >= 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    FloatDup();
    Float1();
    FloatAdd();
    FloatSwap();
    OneMinus();
    FloatDivide();
    FloatLn();
    FloatDivide2();
}
