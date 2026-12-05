/*
 * floatHigh.c -- after floatHigh.asm: the arithmetic (FloatAdd, FloatSub,
 * FloatMultiply, FloatDivide and their 2/10 forms, FloatDIV, FloatNegate,
 * FloatInverse), stack shuffling (FloatSwap, FloatOver, FloatRot,
 * FloatRoll, FloatRollDown), FloatInt, FloatFrac, FloatTrunc,
 * FloatEpsilon, FloatRound, FloatMod, FloatFactorial, Float10ToTheX and
 * the random numbers.
 *
 * The mantissa arithmetic of the asm is the host's double arithmetic
 * (fpstack.h); the special cases of the asm (division by zero, the sign
 * of zero) are kept.
 */
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <timedate.h>
#include <ec.h>
#include "floatConstant.h"
#endif

/* ---- arithmetic ---- */

void _pascal FloatAdd(void)
{
    FpValue b = FloatPopValue(), a = FloatPopValue();
    FloatPushValue(a + b);
}

void _pascal FloatSub(void)
{
    FloatNegate();
    FloatAdd();
}

void _pascal FloatMultiply(void)
{
    FpValue a, b;
    if (!FloatIsNoNAN2())
        return;
    b = FloatPopValue();
    a = FloatPopValue();
    FloatPushValue(a * b);
}

/* FloatDivide: X1 / X2; X2 = 0 gives infinity (the sign of X1 xor X2),
 * X1 = 0 gives 0 */
void _pascal FloatDivide(void)
{
    FpValue a, b;
    if (!FloatIsNoNAN2())
        return;
    b = FloatPopValue();
    a = FloatPopValue();
    if (b == 0) {
        uint64_t s = (FpBits(a) ^ FpBits(b)) & 0x8000000000000000ull;
        FloatPushValue(FpFromBits(s | 0x7ff0000000000000ull));
        return;
    }
    FloatPushValue(a / b);
}

void _pascal FloatMultiply2(void)
{
    if (FloatSign() != 0)
        Float2Scale(1);
}

void _pascal FloatDivide2(void)
{
    if (FloatSign() != 0)
        Float2Scale(-1);
}

void _pascal FloatMultiply10(void)
{
    Float10();
    FloatMultiply();
}

void _pascal FloatDivide10(void)
{
    Float10();
    FloatDivide();
}

/* FloatDIV: trunc(X1 / X2) */
void _pascal FloatDIV(void)
{
    FloatDivide();
    FloatTrunc();
}

/* FloatNegate: zero stays as it is */
void _pascal FloatNegate(void)
{
    FpValue *p = FpElement(1);
    if (p && FloatSign() != 0)
        *p = FpFromBits(FpBits(*p) ^ 0x8000000000000000ull);
}

/* FloatInverse: 1 / X */
void _pascal FloatInverse(void)
{
    Float1();
    FloatSwap();
    FloatDivide();
}

/* ---- stack shuffling ---- */

/* FloatRoll: ( XN .. X1 -- XN-1 .. X1 XN ), N = 1 is the top */
void _pascal FloatRoll(word num)
{
    FpValue *p = FpElement(num);
    FpValue x;
    int i;
    if (!p || num < 2)
        return;
    x = p[0];
    for (i = 0; i < num - 1; i++)
        p[i] = p[i + 1];
    p[num - 1] = x;
}

/* FloatRollDown: ( XN .. X2 X1 -- X1 XN .. X2 ) */
void _pascal FloatRollDown(word num)
{
    FpValue *p = FpElement(num);
    FpValue x;
    int i;
    if (!p || num < 2)
        return;
    x = p[num - 1];
    for (i = num - 1; i > 0; i--)
        p[i] = p[i - 1];
    p[0] = x;
}

void _pascal FloatSwap(void) { FloatRoll(2); }
void _pascal FloatOver(void) { FloatPick(2); }
void _pascal FloatRot(void)  { FloatRoll(3); }

/* ---- integer parts ---- */

/* FloatInt: floor(X), built like the asm version */
void _pascal FloatInt(void)
{
    int s = FloatSign();
    FloatIntFrac();
    if (s >= 0) {
        FloatDrop();
        return;
    }
    if (FloatEq0())
        return;
    Float1();
    FloatSub();
}

/* FloatFrac: X - trunc(X) */
void _pascal FloatFrac(void)
{
    FloatIntFrac();
    FloatSwap();
    FloatDrop();
}

/* FloatEpsilon: ( X -- X eps ), eps has the exponent of X and the mantissa
 * 1: one unit in the last place, here of double (the asm: of GEOS-80) */
void _pascal FloatEpsilon(void)
{
    FpValue x = FloatTopValue();
    uint64_t u = FpBits(x);
    uint64_t s = u & 0x8000000000000000ull;
    int de = (int)((u >> 52) & 0x7ff);
    if (de <= 52)                       /* the ulp is subnormal */
        FloatPushValue(FpFromBits(s | (de ? 1ull << (de - 1) : 1)));
    else
        FloatPushValue(FpFromBits(s | ((uint64_t)(de - 52) << 52)));
}

/* FloatTrunc: X without its fraction; adds one unit in the last place
 * first (the asm's guard against numbers one bit below an integer) */
void _pascal FloatTrunc(void)
{
    int s = FloatSign();
    if (s != 0) {
        FloatAbs();
        FloatEpsilon();
        FloatAdd();
        if (s < 0)
            FloatNegate();
    }
    FloatIntFrac();
    FloatDrop();
}

/* FloatRound: X rounded to numDecimalPlaces */
void _pascal FloatRound(byte numDecimalPlaces)
{
    int s = FloatSign();
    if (s < 0)
        FloatAbs();
    Float10ToTheX(numDecimalPlaces);
    FloatMultiply();
    FloatPoint5();
    FloatAdd();
    FloatTrunc();
    Float10ToTheX((sword)-(sword)numDecimalPlaces);
    FloatMultiply();
    if (s < 0)
        FloatNegate();
}

/* FloatMod: X1 MOD X2, by subtracting X2 * 2^n as the asm; the
 * exponent words of FloatSign (the asm's bx) give n */
void _pascal FloatMod(void)
{
    int cx, di, bx;
    if (!FloatIsNoNAN2())
        return;
    FloatAbs();
    if (FloatSign() == 0) {             /* X2 = 0 */
        FloatDrop();
        FloatDrop();
        FloatErr();
        return;
    }
    FloatRound(0);
    cx = FloatSignExponent();           /* exponent word of |X2| */
    FloatSwap();                        /* ( X2 X1 ) */
    di = FloatSign();
    FloatAbs();
    FloatRound(0);
    bx = FloatSignExponent();           /* exponent word of |X1| */
    if (cx <= bx) {
        cx = bx - cx;
        do {
            FloatOver();                /* ( X2 X1 X2 ) */
            Float2Scale(cx);
            if (FloatComp() >= 0)       /* X1 >= X2 * 2^cx */
                FloatSub();
            else
                FloatDrop();
        } while (--cx >= 0);
    }
    if (di < 0)
        FloatNegate();
    FloatSwap();
    FloatDrop();
}

/* FloatFactorial: int(X)!, an error above FACTORIAL_LIMIT */
void _pascal FloatFactorial(void)
{
    dword n;
    FloatInt();
    if (FpFloatToDword(&n) || n > FACTORIAL_LIMIT) {
        FloatErr();
        return;
    }
    Float1();
    for (; (sdword)n > 1; n--) {
        FloatWordToFloat((word)n);
        FloatMultiply();
    }
}

/* ---- powers of ten ---- */

/* Float10ToTheX: same table + multiplication order as floatHigh.asm */
static const FloatNum tenToTheOnes[10] = {
    {0, 0, 0,      0x8000, 0x3fff}, {0, 0, 0,      0xa000, 0x4002},
    {0, 0, 0,      0xc800, 0x4005}, {0, 0, 0,      0xfa00, 0x4008},
    {0, 0, 0,      0x9c40, 0x400c}, {0, 0, 0,      0xc350, 0x400f},
    {0, 0, 0,      0xf424, 0x4012}, {0, 0, 0x8000, 0x9896, 0x4016},
    {0, 0, 0x2000, 0xbebc, 0x4019}, {0, 0, 0x2800, 0xee6b, 0x401c},
};
static const FloatNum tenToTheTen      = {0, 0, 0xf900, 0x9502, 0x4020};
static const FloatNum tenToTheHundred  = {0xe759, 0xa61b, 0x692c, 0x924d, 0x414b};
static const FloatNum tenToTheThousand = {0xac01, 0xdd3d, 0xb1f9, 0xf38d, 0x4cf8};

static void IncorporatePwrOfTenMultiple(const FloatNum *pwr, int multiple)
{
    int i;
    if (multiple == 0) {
        Float1();
    } else {
        PushFPNum(pwr);
        if (multiple > 1) {
            FloatDup();
            for (i = multiple - 1; i > 0; i--) {
                FloatOver();
                FloatMultiply();
            }
            FloatSwap();
            FloatDrop();
        }
    }
    FloatMultiply();
}

void _pascal Float10ToTheX(sword exponent)
{
    int neg;
    unsigned ax;
    if (exponent < DECIMAL_EXPONENT_LOWER_LIMIT) {
        Float0();
        return;
    }
    neg = exponent < 0;
    ax = neg ? (unsigned)-exponent : (unsigned)exponent;
    PushFPNum(&tenToTheOnes[ax % 10]);
    ax /= 10;
    if (ax) { IncorporatePwrOfTenMultiple(&tenToTheTen,      ax % 10); ax /= 10; }
    if (ax) { IncorporatePwrOfTenMultiple(&tenToTheHundred,  ax % 10); ax /= 10; }
    if (ax) { IncorporatePwrOfTenMultiple(&tenToTheThousand, ax % 10); }
    if (neg)
        FloatInverse();
}

/* ---- random numbers ---- */

/*
 * FloatRandom: x = frac((x * RANDOM_A + 1) / 2^32) * 2^32, returns
 * x / 2^32 in [0, 1).  The asm computed it in the 64-bit mantissa, where
 * it is exact; here in integers: x is the remainder of a truncating
 * division by 2^32, so it keeps its sign (a negative seed stays negative,
 * as in the asm).
 */
#define RANDOM_A 3141592621u

static FpValue NextRandom(int64_t *x)
{
    uint64_t mag;
    int neg = *x < 0;
    uint64_t ax = (uint64_t)(neg ? -*x : *x);
    if (!neg)
        mag = ax * RANDOM_A + 1;            /* < 2^64 */
    else
        mag = ax * RANDOM_A - 1;            /* |-(a x) + 1| */
    mag &= 0xffffffffull;
    *x = neg ? -(int64_t)mag : (int64_t)mag;
    return FpScale((FpValue)*x, -32);
}

void _pascal FloatRandom(void)
{
    int64_t *x = FpRandomX();
    FloatPushValue(x ? NextRandom(x) : 0.0);
}

/* FloatRandomize: seed the generator (a seed passed or the time) and
 * run it three times */
void _pascal FloatRandomize(RandomGenInitFlags rgiflag, dword seed)
{
    int64_t *x = FpRandomX();
    if (!(rgiflag & RGIF_USE_SEED)) {
#ifndef FP_STANDALONE
        TimerDateAndTime t;
        TimerGetDateAndTime(&t);
        /* the asm used cx:dx of TimerGetDateAndTime as the seed */
        seed = ((dword)(t.TDAT_dayOfWeek | (t.TDAT_hours << 8)) << 16) |
               (word)(t.TDAT_minutes | (t.TDAT_seconds << 8));
#endif
    }
    if (!x)
        return;
    *x = (sdword)seed;                  /* FloatDwordToFloat: signed */
    (void)NextRandom(x);
    (void)NextRandom(x);
    (void)NextRandom(x);
}

/* FloatRandomN: a random integer in [0, N) */
void _pascal FloatRandomN(void)
{
    FloatDup();
    Float0();
    if (FloatCompAndDrop() <= 0) {
        FloatDrop();
        FloatErr();
        return;
    }
    FloatRandom();
    FloatMultiply();
    FloatTrunc();
}
