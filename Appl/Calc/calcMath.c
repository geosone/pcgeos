/***********************************************************************
 * calcMath.c -- the arithmetic of the Calculator (calcMath.asm) in C.
 *
 * A DDFixed is a signed 64 bit number, 32 bits of integer and 32 bits of
 * fraction.  The routines keep what the assembly code did, also where
 * it is not what one would expect:
 *
 *  - CalcMultiply adds the 16 bit partial products of the magnitudes
 *    without the lowest word (the carry from it is lost) and rounds on
 *    the bit below the result; a negative product that rounds to
 *    zero (-3 x 0) is an overflow (the result is negated and must then
 *    be negative);
 *  - CalcDivide has no overflow check: the quotient is the low 64 bits
 *    of the 96 bit one, a divisor of 2^63 or more rounds wrongly (the
 *    remainder is doubled in 64 bits);
 *  - CalcAToF is an overflow for "-0" and for "-", as the negated
 *    result must be negative;
 *  - CalcFToA stops at the precision with a rounding on the next digit
 *    only (half up in the decimal, trailing zeros dropped).
 *
 * The carry that the assembly routines returned is TRUE here.
 ***********************************************************************/
#include "calcMath.h"

typedef unsigned long long	U64;
typedef unsigned int		U32;
typedef unsigned short		U16;

static U64 Pack(const DDFixed *v)
{
    return ((U64) (U32) v->DDF_int << 32) | v->DDF_frac;
}

static void Unpack(DDFixed *v, U64 x)
{
    v->DDF_int = (sdword) (U32) (x >> 32);
    v->DDF_frac = (U32) x;
}

/***********************************************************************
 *		CalcAdd, CalcSubtract
 ***********************************************************************/
Boolean CalcAdd(DDFixed *a, const DDFixed *b)
{
    U64 x = Pack(a), y = Pack(b), s = x + y;

    Unpack(a, s);
    /* (OF: the operands have the same sign, the sum another) */
    return (~(x ^ y) & (x ^ s)) >> 63 ? TRUE : FALSE;
}

Boolean CalcSubtract(DDFixed *a, const DDFixed *b)
{
    U64 x = Pack(a), y = Pack(b), d = x - y;

    Unpack(a, d);
    return ((x ^ y) & (x ^ d)) >> 63 ? TRUE : FALSE;
}

/***********************************************************************
 *		CalcMultiply
 ***********************************************************************/
/* the words of a number, the low one first */
static void Words(const DDFixed *v, U16 w[4])
{
    w[0] = (U16) v->DDF_frac;
    w[1] = (U16) (v->DDF_frac >> 16);
    w[2] = (U16) v->DDF_int;
    w[3] = (U16) ((U32) v->DDF_int >> 16);
}

static void FromWords(DDFixed *v, U16 w0, U16 w1, U16 w2, U16 w3)
{
    v->DDF_frac = (U32) w0 | ((U32) w1 << 16);
    v->DDF_int = (sdword) ((U32) w2 | ((U32) w3 << 16));
}

/* CalcNegDSDI */
static void Negate(DDFixed *v)
{
    Unpack(v, 0 - Pack(v));
}

#define LO(n)	((U16) pp[n])
#define HI(n)	((U16) (pp[n] >> 16))
/* adc reg, value: the carry in cf */
#define ADC(reg, v) \
    do { U32 t_ = (U32) (reg) + (U32) (v) + cf; (reg) = (U16) t_; \
	 cf = t_ >> 16; } while (0)
/* add reg, value */
#define ADD(reg, v) do { cf = 0; ADC(reg, v); } while (0)

Boolean CalcMultiply(DDFixed *a, const DDFixed *b)
{
    DDFixed x = *a, y = *b;
    U16 xw[4], yw[4];
    U32 pp[16], cf, acc;
    U16 w1, bx = 0, cx = 0, dx = 0, si = 0;
    int negative = 0, i, j;
    DDFixed r;

    if (y.DDF_int < 0) {
	Negate(&y);
	negative = !negative;
    }
    if (x.DDF_int < 0) {
	Negate(&x);
	negative = !negative;
    }
    Words(&x, xw);
    Words(&y, yw);
    /* the partial products: word i of the second number times word j
     * of the first one, of the weight of word i + j */
    for (i = 0; i < 4; i++)
	for (j = 0; j < 4; j++)
	    pp[4 * i + j] = (U32) yw[i] * xw[j];

    /* the sums by weight (the word of weight 1 in w1, the words of
     * weight 2 to 5 in bx, cx, dx, si; the carries out of the groups
     * are or'ed in acc) */
    w1 = LO(1);
    ADD(w1, HI(0));
    ADC(bx, HI(1)); ADC(cx, HI(2)); ADC(dx, HI(3)); ADC(si, HI(7));
    acc = cf;
    ADD(w1, LO(4));
    ADC(bx, LO(2)); ADC(cx, LO(3)); ADC(dx, HI(6)); ADC(si, HI(10));
    acc |= cf;
    ADD(bx, HI(4));
    ADC(cx, HI(5)); ADC(dx, HI(9)); ADC(si, LO(11));
    acc |= cf;
    ADD(bx, LO(5));
    ADC(cx, LO(6)); ADC(dx, LO(7)); ADC(si, HI(13));
    acc |= cf;
    ADD(bx, LO(8));
    ADC(cx, HI(8)); ADC(dx, LO(10)); ADC(si, LO(14));
    acc |= cf;
    ADD(cx, LO(9));
    ADC(dx, HI(12)); ADC(si, 0);
    acc |= cf;
    ADD(cx, LO(12));
    ADC(dx, LO(13)); ADC(si, 0);
    acc |= cf;
    /* the rounding: the highest bit of the word of weight 1 */
    cf = w1 >> 15;
    ADC(bx, 0); ADC(cx, 0); ADC(dx, 0); ADC(si, 0);
    acc |= cf;
    FromWords(&r, bx, cx, dx, si);

    if (negative) {
	Negate(&r);
	*a = r;
	if (r.DDF_int >= 0)
	    return TRUE;
    } else {
	*a = r;
	if (r.DDF_int < 0)
	    return TRUE;
    }
    /* what is left of weight 6 and 7, and a carry out of a group */
    return ((acc & 1) | HI(11) | HI(14) | LO(15) | HI(15)) ? TRUE : FALSE;
}

/***********************************************************************
 *		CalcUDivide, CalcDivide
 ***********************************************************************/
Boolean CalcUDivide(DDFixed *a, const DDFixed *b)
{
    U64 divisor = Pack(b), hi = Pack(a), partial = 0, top;
    U32 lo = 0;
    int i;

    if (!divisor)
	return TRUE;
    /* the 96 bit dividend (hi:lo = a << 32), shifted out into the
     * partial remainder, the quotient shifted in below */
    for (i = 0; i < 96; i++) {
	top = hi >> 63;
	hi = (hi << 1) | (lo >> 31);
	lo <<= 1;
	partial = (partial << 1) | top;
	if (partial >= divisor) {
	    lo |= 1;
	    partial -= divisor;
	}
    }
    /* rounded half up: the remainder doubled (with the top bit of the
     * quotient shifted in, as the assembly code did) */
    partial = (partial << 1) | (hi >> 63);
    {
	U64 q = ((hi & 0xffffffffULL) << 32) | lo;

	if (partial >= divisor)
	    q++;
	Unpack(a, q);
    }
    return FALSE;
}

Boolean CalcDivide(DDFixed *a, const DDFixed *b)
{
    DDFixed x = *a, y = *b;
    int negative = 0;

    if (y.DDF_int < 0) {
	Negate(&y);
	negative = !negative;
    }
    if (x.DDF_int < 0) {
	Negate(&x);
	negative = !negative;
    }
    if (CalcUDivide(&x, &y))
	return TRUE;
    if (negative)
	Negate(&x);
    *a = x;
    return FALSE;
}

/***********************************************************************
 *		CalcAToF
 ***********************************************************************/
/* 10^n, the last one twice: a count of 10 is divided in two steps */
static const U32 powersOfTen[11] = {
    1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000,
    1000000000, 1000000000
};

/* CalcCvtInt: the digits to a 32 bit number; the character after them
 * in *last; TRUE: overflow */
static Boolean CvtInt(const char **s, U32 *value, char *last)
{
    U32 v = 0;
    char c;

    for (;;) {
	c = *(*s)++;
	if (c < '0' || c > '9') {
	    *last = c;
	    *value = v;
	    return FALSE;
	}
	if (v > (0xffffffffU - (U32) (c - '0')) / 10) {
	    *last = c;
	    *value = v;
	    return TRUE;
	}
	v = v * 10 + (U32) (c - '0');
    }
}

/* CalcCvtFrac: at most 10 digits to a 32 bit number (the digit that
 * does not fit and the following are dropped); their count */
static word CvtFrac(const char **s, U32 *value)
{
    U32 v = 0;
    word n;
    char c;

    for (n = 0; n < 10; ) {
	c = *(*s)++;
	if (c < '0' || c > '9')
	    break;
	if (v > (0xffffffffU - (U32) (c - '0')) / 10)
	    break;
	v = v * 10 + (U32) (c - '0');
	n++;
    }
    *value = v;
    return n;
}

Boolean CalcAToF(char decimalChar, const char *text, DDFixed *result)
{
    const char *s = text;
    int negative = 0;
    U32 intPart, fracInt;
    char last;
    DDFixed r;

    r.DDF_frac = 0;
    if (*s == '-') {
	s++;
	negative = 1;
    }
    if (CvtInt(&s, &intPart, &last)) {
	r.DDF_int = 0;
	*result = r;
	return TRUE;
    }
    r.DDF_int = (sdword) intPart;
    if (last == decimalChar) {
	DDFixed temp, divisor;
	word count = CvtFrac(&s, &fracInt);

	temp.DDF_frac = 0;
	temp.DDF_int = (sdword) fracInt;
	do {
	    divisor.DDF_frac = 0;
	    divisor.DDF_int = (sdword) powersOfTen[count];
	    CalcUDivide(&temp, &divisor);
	    count = count > 9 ? count - 9 : 0;
	} while (count);
	r.DDF_frac = temp.DDF_frac;
    }
    if (negative) {
	Negate(&r);
	*result = r;
	return r.DDF_int >= 0;
    }
    *result = r;
    return r.DDF_int < 0;
}

/***********************************************************************
 *		CalcFToA
 ***********************************************************************/
/* an unsigned number in decimal at p (no null); the end */
static char *UToA(char *p, U32 v)
{
    char tmp[12];
    int n = 0;

    do {
	tmp[n++] = (char) ('0' + v % 10);
	v /= 10;
    } while (v);
    while (n)
	*p++ = tmp[--n];
    return p;
}

/* nextDigit: the next digit of a fraction (it times 10, the digit is
 * what is above the 32 bits) */
static char NextDigit(U32 *frac)
{
    U64 t = (U64) *frac * 10;

    *frac = (U32) t;
    return (char) (t >> 32);
}

void CalcFToA(char decimalChar, word precision, const DDFixed *value,
	      char *buffer)
{
    char *p = buffer, *decimalAddr, *si;
    U64 mag = Pack(value);
    U32 intPart, frac;
    byte fracCount = (byte) precision;
    char al;
    U32 extra = 0;		/* what the integer part gets from the rounding */

    if (value->DDF_int < 0) {
	*p++ = '-';
	mag = 0 - mag;
    }
    intPart = (U32) (mag >> 32);
    frac = (U32) mag;
    p = UToA(p, intPart);
    if (!frac) {
	*p = '\0';
	return;
    }
    decimalAddr = p;
    *p++ = decimalChar;
    if (fracCount) {
	for (;;) {
	    *p++ = NextDigit(&frac);
	    if (!--fracCount)
		break;
	    if (!frac)
		goto toAscii;
	}
    }
    /* round: on the next digit */
    al = NextDigit(&frac);
    si = p - 1;
    if (al < 5) {
	/* the zeros at the end dropped */
	for (;;) {
	    int atDecimal = si == decimalAddr;

	    al = *si--;
	    if (atDecimal) {
		extra = 0;
		goto noFractionLeft;
	    }
	    p--;
	    if (al != 0) {
		*p++ = al;
		goto toAscii;
	    }
	}
    }
    for (;;) {
	int atDecimal = si == decimalAddr;

	al = *si--;
	if (atDecimal) {
	    extra = 1;
	    goto noFractionLeft;
	}
	p--;
	if (++al != 10) {
	    *p++ = al;
	    goto toAscii;
	}
	/* a 9 becomes 0 and is dropped, the digit before it is rounded */
    }

toAscii:
    for (si = decimalAddr + 1; si < p; si++)
	*si = (char) (*si + '0');
    *p = '\0';
    return;

noFractionLeft:
    /* no fraction is left: the integer part (plus the rounding) alone,
     * a negative zero without its '-' */
    intPart += extra;
    p = buffer;
    if (*p == '-') {
	p++;
	if (!intPart)
	    p--;
    }
    p = UToA(p, intPart);
    *p = '\0';
}
