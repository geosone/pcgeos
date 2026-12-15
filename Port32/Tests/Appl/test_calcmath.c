/*
 * test_calcmath.c -- the arithmetic of the Calculator (Appl/Calc/calcMath.c,
 * calcMath.asm in C) on its own, against known values: the 32.32 fixed
 * point operations with their carry results, the rounding (half up), the
 * quirks of the assembly code kept (a negative product that rounds to 0 is
 * an overflow, "-0" and "-" are not numbers, the ten decimals of a text),
 * and the text of a number at the precisions.
 */
#include <geos.h>
#include "calcMath.h"

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fails++; \
	printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static DDFixed D(long i, unsigned long f)
{
    DDFixed v;

    v.DDF_int = i;
    v.DDF_frac = f;
    return v;
}

#define HALF	0x80000000UL
#define IS(v, i, f) ((v).DDF_int == (i) && (v).DDF_frac == (unsigned long) (f))

static void Str(const char *text, DDFixed *v, Boolean *ovf)
{
    *ovf = CalcAToF('.', text, v);
}

static const char *Fmt(const DDFixed *v, word prec)
{
    static char buf[40];

    CalcFToA('.', prec, v, buf);
    return buf;
}

int main(void)
{
    DDFixed a, b, c;
    Boolean o;
    int i;

    /* add, subtract */
    a = D(1, HALF); b = D(2, HALF);
    CHECK(!CalcAdd(&a, &b) && IS(a, 4, 0));
    a = D(1, 0); b = D(2, 0);
    CHECK(!CalcSubtract(&a, &b) && IS(a, -1, 0));
    a = D(0x7fffffff, 0); b = D(1, 0);
    CHECK(CalcAdd(&a, &b));
    a = D((long) 0x80000000UL, 0); b = D(1, 0);
    CHECK(CalcSubtract(&a, &b));
    a = D(0, 0xffffffffUL); b = D(0, 1);
    CHECK(!CalcAdd(&a, &b) && IS(a, 1, 0));

    /* multiply */
    a = D(12, 0); b = D(30, 0);
    CHECK(!CalcMultiply(&a, &b) && IS(a, 360, 0));
    a = D(0, HALF); b = D(0, HALF);
    CHECK(!CalcMultiply(&a, &b) && IS(a, 0, 0x40000000UL));
    a = D(-3, 0); b = D(4, 0);
    CHECK(!CalcMultiply(&a, &b) && IS(a, -12, 0));
    a = D(-3, 0); b = D(-4, 0);
    CHECK(!CalcMultiply(&a, &b) && IS(a, 12, 0));
    a = D(0x10000, 0); b = D(0x8000, 0);
    CHECK(CalcMultiply(&a, &b));		/* 2^31 does not fit */
    a = D(0x10000, 0); b = D(0x7fff, 0);
    CHECK(!CalcMultiply(&a, &b) && IS(a, 0x7fff0000L, 0));
    /* the quirk: a negative product that rounds to 0 is an overflow */
    a = D(-3, 0); b = D(0, 0);
    CHECK(CalcMultiply(&a, &b));
    a = D(3, 0); b = D(0, 0);
    CHECK(!CalcMultiply(&a, &b) && IS(a, 0, 0));

    /* divide */
    a = D(1, 0); b = D(3, 0);
    CHECK(!CalcDivide(&a, &b) && IS(a, 0, 0x55555555UL));
    a = D(2, 0); b = D(3, 0);
    CHECK(!CalcDivide(&a, &b) && IS(a, 0, 0xaaaaaaabUL));	/* half up */
    a = D(42, 0); b = D(0, 0);
    CHECK(CalcDivide(&a, &b));
    a = D(-1, 0); b = D(2, 0);
    CHECK(!CalcDivide(&a, &b) && IS(a, -1, HALF));		/* -0.5 */
    a = D(-1, 0); b = D(-2, 0);
    CHECK(!CalcDivide(&a, &b) && IS(a, 0, HALF));
    a = D(10, 0); b = D(4, 0);
    CHECK(!CalcDivide(&a, &b) && IS(a, 2, HALF));
    a = D(5, 0); b = D(5, 0);
    CHECK(!CalcUDivide(&a, &b) && IS(a, 1, 0));

    /* text to number */
    Str("12", &a, &o);	CHECK(!o && IS(a, 12, 0));
    Str("0.5", &a, &o);	CHECK(!o && IS(a, 0, HALF));
    Str("-0.5", &a, &o);	CHECK(!o && IS(a, -1, HALF));
    Str("-12", &a, &o);	CHECK(!o && IS(a, -12, 0));
    Str(".25", &a, &o);	CHECK(!o && IS(a, 0, 0x40000000UL));
    Str("2147483647", &a, &o);	CHECK(!o && IS(a, 0x7fffffffL, 0));
    Str("2147483648", &a, &o);	CHECK(o);	/* the integer is signed */
    Str("4294967296", &a, &o);	CHECK(o);
    Str("-0", &a, &o);	CHECK(o);		/* the quirk */
    Str("-", &a, &o);	CHECK(o);
    Str("0.1234567891", &b, &o);	CHECK(!o);	/* ten decimals */
    c = D(0, 0);
    /* a text converted and back at ten places comes out the same */
    CHECK(!strcmp(Fmt(&b, 10), "0.1234567891") ||
	  !strcmp(Fmt(&b, 10), "0.1234567892"));
    printf("0.1234567891 -> %s\n", Fmt(&b, 10));

    /* number to text */
    a = D(42, 0);			CHECK(!strcmp(Fmt(&a, 2), "42"));
    a = D(0, HALF);			CHECK(!strcmp(Fmt(&a, 2), "0.5"));
    a = D(-1, HALF);			CHECK(!strcmp(Fmt(&a, 2), "-0.5"));
    a = D(0, 0x55555555UL);
    CHECK(!strcmp(Fmt(&a, 2), "0.33"));
    CHECK(!strcmp(Fmt(&a, 9), "0.333333333"));
    a = D(0, 0xaaaaaaabUL);
    CHECK(!strcmp(Fmt(&a, 2), "0.67"));
    a = D(0, 0xfd70a3d7UL);		/* .99 */
    CHECK(!strcmp(Fmt(&a, 1), "1"));	/* rounded up, zeros trimmed */
    a = D(-12, 0);			CHECK(!strcmp(Fmt(&a, 2), "-12"));
    a = D(0, 0);			CHECK(!strcmp(Fmt(&a, 2), "0"));
    a = D(7, 0x1999999aUL);		/* 7.1 */
    CHECK(!strcmp(Fmt(&a, 2), "7.1"));
    CHECK(!strcmp(Fmt(&a, 0), "7"));

    /* 1/3 and 50% through the operations */
    a = D(1, 0); b = D(3, 0);
    CalcDivide(&a, &b);
    CHECK(!strcmp(Fmt(&a, 2), "0.33"));
    a = D(50, 0); b = D(100, 0);
    CalcDivide(&a, &b);
    CHECK(!strcmp(Fmt(&a, 2), "0.5"));
    a = D(200, 0); Str("8.25", &b, &o); c = D(100, 0);
    CalcMultiply(&a, &b); CalcDivide(&a, &c);
    CHECK(!strcmp(Fmt(&a, 2), "16.5"));

    (void) i;
    printf(fails ? "calcmath: %d failures\n" : "calcmath: ok\n", fails);
    return fails ? 1 : 0;
}
