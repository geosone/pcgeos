/*
 * floatHigh.c -- after floatHigh.asm: the arithmetic (FloatAdd, FloatSub,
 * FloatMultiply, FloatDivide and their 2/10 forms, FloatDIV, FloatNegate,
 * FloatInverse), stack shuffling (FloatSwap, FloatOver, FloatRot,
 * FloatRoll, FloatRollDown), FloatInt, FloatFrac, FloatTrunc,
 * FloatEpsilon, FloatRound, FloatMod, FloatFactorial, Float10ToTheX and
 * the random numbers.
 *
 * FloatAdd, FloatMultiply, FloatDivide and FloatMultiply10 are the asm's
 * integer arithmetic on the 64-bit mantissa: the same alignment, guard
 * word and rounding (to nearest, ties to even, with the asm's few
 * deviations, marked QUIRK), the same handling of the 16-bit exponent
 * word.  The registers of the asm are named in the comments.
 */
#include "fpstack.h"
#ifndef FP_STANDALONE
#include <timedate.h>
#include <ec.h>
#include "floatConstant.h"
#endif

#define TOP_BIT 0x8000000000000000ull

/* the asm's "or al, ah; clr ah": fold the guard word into its low byte */
static word FoldGuard(word g)
{
    return (word)(byte)(g | (g >> 8));
}

/* ---- arithmetic ---- */

/* FloatAdd: ( X1 X2 -- X1+X2 ).  The smaller number (by exponent, then
 * mantissa) is shifted right into the guard word ax: its high bit is the
 * guard bit, the next the round bit, the rest sticky. */
void _pascal FloatAdd(void)
{
    FpValue *p1, x2;
    uint64_t m, m1;             /* bx:di:dx:bp, X1's mantissa */
    word ax, cx, g, ah, al;

    if (FpDepth() < 2) {
#ifndef FP_STANDALONE
        EC_ERROR(FLOAT_INSUFFICIENT_ARGUMENTS_ON_STACK);
#endif
        return;
    }
    x2 = FloatPopValue();
    p1 = FpElement(1);

    m = FpMant(&x2);
    m1 = FpMant(p1);
    cx = (word)(x2.F_exponent & 0x7fff);
    ax = (word)(p1->F_exponent & 0x7fff);
    if (cx > ax || (cx == ax && m > m1)) {
        /* the registers hold the larger number: exchange, the result
         * gets the sign of the larger one */
        word e = x2.F_exponent;
        uint64_t t = m;
        m = m1;
        m1 = t;
        x2.F_exponent = p1->F_exponent;
        p1->F_exponent = e;
        t = cx;
        cx = ax;
        ax = (word)t;
    }

    /* align the binary points */
    cx = (word)(ax - cx);
    g = 0;
    if (cx >= 0x10) {
        g = (word)m;
        if (cx < 0x20) {
            m >>= 16;
            cx -= 0x10;
        } else {
            g = (word)(FoldGuard(g) | (word)(m >> 16));
            if (cx < 0x30) {
                m >>= 32;
                cx -= 0x20;
            } else {
                g = (word)(FoldGuard(g) | (word)(m >> 32));
                if (cx < 0x40) {
                    m >>= 48;
                    cx -= 0x30;
                } else {
                    g = (word)(FoldGuard(g) | (word)(m >> 48));
                    m = 0;
                    cx -= 0x40;
                    if (cx == 0)
                        goto aligned;
                    if (cx != 1) {
                        g = FoldGuard(g);
                        goto aligned;
                    }
                    goto shiftBits;
                }
            }
        }
    }
    if (cx >= 8) {                      /* a byte at once */
        g = (word)(FoldGuard(g) | ((word)(byte)m << 8));
        m >>= 8;
        cx -= 8;
    }
shiftBits:
    if (cx != 0) {
        ah = (word)(g >> 8);
        al = (word)((g | (ah & 0x7f)) & 0xff);
        ah &= 0x80;
        while (cx-- > 0) {              /* rcr bx, di, dx, bp, ah */
            ah = (word)((ah >> 1) | ((word)(m & 1) << 7));
            m >>= 1;
        }
        g = (word)((ah << 8) | al);
    }

aligned:
    if (!((x2.F_exponent ^ p1->F_exponent) & 0x8000)) {
        /* the same sign: add */
        uint64_t sum = m1 + m;
        if (sum < m) {                  /* carry out: shift it back in */
            g = FoldGuard(g);
            p1->F_exponent++;
            g = (word)(g | ((word)(sum & 1) << 15));
            sum = (sum >> 1) | TOP_BIT;
        }
        if (g & 0x8000) {
            if ((g & 0x7fff) || (sum & 1)) {
                if (++sum == 0) {       /* all ones rounded up */
                    sum = TOP_BIT;
                    p1->F_exponent++;
                }
            }
        }
        FpSetMant(p1, sum);
        return;
    }

    /* different signs: X1 - X2 - guard */
    {
        uint64_t d;
        word ng = (word)(0u - g);
        d = m1 - m - (g != 0);

        if (d & TOP_BIT) {              /* no shift */
            if (ng & 0x8000) {
                if ((ng & 0x7fff) || (d & 1))
                    d++;                /* cannot carry out */
            }
            FpSetMant(p1, d);
            return;
        }
        if (!(d & 0x4000000000000000ull)) {
            /* a shift of 2 or more bits: exact (one guard bit at most) */
            p1->F_exponent--;
            d = (d << 1) | (ng >> 15);
            FpSetMant(p1, d);
            FloatNormalize(p1);
            return;
        }
        /* one bit of shift, after rounding at that bit */
        if (ng & 0x4000) {
            if ((ng & 0x3fff) || (ng & 0x8000)) {
                if (ng & 0x8000)        /* add ah, 80h carries */
                    d++;
                ng = (word)(ng + 0x8000);
                if (d & TOP_BIT) {
                    FpSetMant(p1, d);
                    return;
                }
            }
        }
        p1->F_exponent--;
        d = (d << 1) | (ng >> 15);
        FpSetMant(p1, d);
    }
}

void _pascal FloatSub(void)
{
    FloatNegate();
    FloatAdd();
}

/* the zero and the infinity of FloatMultiply and FloatDivide (FloatZero,
 * FloatInfinity); x2 is the number taken off the stack */
static void SetZero(FpValue *p1)
{
    p1->F_exponent = 0;
    FpSetMant(p1, 0);
}

static void SetInfinity(FpValue *p1, const FpValue *x2)
{
    p1->F_exponent = (word)(((x2->F_exponent ^ p1->F_exponent) & 0x8000) |
                            0x7fff);
    FpSetMant(p1, TOP_BIT);
}

/* the 128-bit product of two mantissas */
static void Mul64(uint64_t a, uint64_t b, uint64_t *hi, uint64_t *lo)
{
    uint64_t a0 = a & 0xffffffffu, a1 = a >> 32;
    uint64_t b0 = b & 0xffffffffu, b1 = b >> 32;
    uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);
    *lo = (mid << 32) | (p00 & 0xffffffffu);
    *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

/* FloatMultiply: ( X1 X2 -- X1*X2 ), rounded to nearest even */
void _pascal FloatMultiply(void)
{
    FpValue *p1, x2;
    uint64_t hi, lo;
    word ax, bx, sign, g;

    if (!FloatIsNoNAN2())
        return;
    x2 = FloatPopValue();
    p1 = FpElement(1);

    ax = x2.F_exponent;
    bx = p1->F_exponent;
    if (ax == 0 || bx == 0) {
        SetZero(p1);
        return;
    }
    sign = (word)((ax ^ bx) & 0x8000);
    ax &= 0x7fff;
    bx &= 0x7fff;
    if ((word)(ax + bx) <= 0x3ffe) {    /* sub ax, 3ffeh; jbe */
        SetZero(p1);
        return;
    }
    ax = (word)(ax + bx - 0x3ffe);
    if (ax >= 0x7ffe) {
        SetInfinity(p1, &x2);
        return;
    }
    p1->F_exponent = (word)(ax | sign);

    Mul64(FpMant(&x2), FpMant(p1), &hi, &lo);
    /* the guard word: the high word of the low half, the rest folded
     * into its low byte */
    g = (word)(FoldGuard((word)(lo | (lo >> 16) | (lo >> 32))) |
               (word)(lo >> 48));
    if (!(hi & TOP_BIT)) {
        p1->F_exponent--;
        hi = (hi << 1) | (g >> 15);
        g = (word)(g << 1);
    }
    if (g & 0x8000) {
        if ((g & 0x7fff) || (hi & 1)) {
            if (++hi == 0) {
                hi = TOP_BIT;
                p1->F_exponent++;
            }
        }
    }
    FpSetMant(p1, hi);
    if (hi == 0)
        p1->F_exponent &= 0x8000;
}

/* FloatDivide: ( X1 X2 -- X1/X2 ).  X2 = 0 (its exponent word) gives
 * infinity with the sign of X1 xor X2, X1 = 0 gives 0.  The asm's long
 * division gives the exact quotient and remainder; the rounding compares
 * the remainder with half the divisor.  QUIRK: if the quotient has 65
 * bits, the asm shifts its last bit into the rounding byte but loses a
 * remainder below the half: an exact tie is then assumed. */
void _pascal FloatDivide(void)
{
    FpValue *p1, x2;
    uint64_t n, d, q, r, half;
    word ax, bx, sign, al;
    int bit64, i;

    if (!FloatIsNoNAN2())
        return;
    x2 = FloatPopValue();
    p1 = FpElement(1);

    ax = x2.F_exponent;
    if (ax == 0) {
        SetInfinity(p1, &x2);
        return;
    }
    bx = p1->F_exponent;
    if (bx == 0) {
        SetZero(p1);
        return;
    }
    sign = (word)((ax ^ bx) & 0x8000);
    ax &= 0x7fff;
    bx &= 0x7fff;
    {
        int e = (int)bx - (int)ax + 0x3fff;
        if (e > 0x7fff) {               /* jo */
            SetInfinity(p1, &x2);
            return;
        }
        e--;
        if (e <= 0) {
            SetZero(p1);
            return;
        }
        p1->F_exponent = (word)((e & 0x7fff) | sign);
    }

    n = FpMant(p1);
    d = FpMant(&x2);
    if (d == 0) {
        /* Port32: an unnormalized zero divisor; the asm divided by
         * garbage here */
        SetInfinity(p1, &x2);
        return;
    }
    bit64 = n >= d;
    r = bit64 ? n - d : n;
    q = 0;
    for (i = 0; i < 64; i++) {
        int top = (r & TOP_BIT) != 0;
        r <<= 1;
        q <<= 1;
        if (top || r >= d) {
            r -= d;
            q |= 1;
        }
    }

    half = d >> 1;
    if (r > half)
        al = 0xc0;
    else if (r == half)
        al = (d & 1) ? 0 : 0x80;
    else
        al = 0;
    if (bit64) {
        al = (word)(((q & 1) << 7) | (al >> 1));
        q = (q >> 1) | TOP_BIT;
        p1->F_exponent++;
    }
    if (al & 0x80) {
        if ((al & 0x7f) || (q & 1)) {
            if (++q == 0) {
                q = TOP_BIT;
                p1->F_exponent++;
            }
        }
    }
    FpSetMant(p1, q);
    if (q == 0)
        p1->F_exponent &= 0x8000;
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

/* FloatMultiply10: 10 m 2^e = 1.25 m 2^(e+3), 1.25 m = m + m/4 with two
 * guard bits, rounded to nearest even */
void _pascal FloatMultiply10(void)
{
    FpValue *p = FpElement(1);
    uint64_t m, sum;
    word ax, bx;

    if (!p)
        return;
    ax = p->F_exponent;
    if (!(ax & 0x7fff))
        return;
    m = FpMant(p);
    bx = (word)((m & 3) << 14);
    sum = (m >> 2) + m;
    if (sum < m) {
        bx = (word)(((sum & 1) << 15) | (bx >> 1));
        sum = (sum >> 1) | TOP_BIT;
        ax++;
    }
    if (bx & 0x8000) {
        if ((bx & 0x7f00) || (sum & 1)) {
            if (++sum == 0) {
                sum = TOP_BIT;
                ax++;
            }
        }
    }
    p->F_exponent = (word)(ax + 3);
    FpSetMant(p, sum);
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
        p->F_exponent ^= 0x8000;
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

/* FloatEpsilon: ( X -- X eps ), eps has the exponent and sign of X and
 * the mantissa 1, normalized: one unit in the last place of X */
void _pascal FloatEpsilon(void)
{
    FpValue *p;
    FloatDup();
    p = FpElement(1);
    if (!p)
        return;
    FpSetMant(p, 1);
    FloatNormalize(p);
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
    cx = FloatSignExponent();           /* exponent word of |X2|, unrounded */
    FloatRound(0);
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
 * FloatRandom: X = frac((a X + 1) / 2^32) * 2^32 on the stack as the asm,
 * returns X / 2^32.  QUIRK: the asm loaded RANDOM_A = 3141592621 as
 * "mov dx, high RANDOM_A; mov ax, low RANDOM_A", and Esp's high and low
 * are the bytes of the low word (0e62dh): a is 00e6002dh = 15073325.
 * The state X is a GEOS-80 number in the FloatStackVars.
 */
#define RANDOM_A_AS_LOADED 0x00e6002dL

void _pascal FloatRandom(void)
{
    FloatNum *x = FpRandomX();
    if (!x)
        return;
    FloatPushValue(*x);
    FloatDwordToFloat(RANDOM_A_AS_LOADED);
    FloatMultiply();
    Float1();
    FloatAdd();
    Float2Scale(-32);
    FloatIntFrac();
    FloatSwap();
    FloatDrop();
    FloatDup();
    Float2Scale(32);
    x = FpRandomX();                    /* the block may have moved */
    *x = FloatPopValue();
}

/* FloatRandomize: seed the generator (a seed passed or the time) and
 * run it three times */
void _pascal FloatRandomize(RandomGenInitFlags rgiflag, dword seed)
{
    if (!(rgiflag & RGIF_USE_SEED)) {
#ifndef FP_STANDALONE
        TimerDateAndTime t;
        TimerGetDateAndTime(&t);
        /* the asm used cx:dx of TimerGetDateAndTime as the seed */
        seed = ((dword)(t.TDAT_dayOfWeek | (t.TDAT_hours << 8)) << 16) |
               (word)(t.TDAT_minutes | (t.TDAT_seconds << 8));
#endif
    }
    if (!FpRandomX())
        return;
    FloatDwordToFloat((sdword)seed);
    *FpRandomX() = FloatPopValue();
    FloatRandom();
    FloatRandom();
    FloatRandom();
    FloatIncSP(3);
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
