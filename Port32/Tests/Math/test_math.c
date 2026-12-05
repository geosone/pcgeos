/*
 * test_math.c -- the math library (Library/Math, math.geo) in the C
 * kernel, each routine taken by its entry number (math.gp's), so the
 * host's math library of this program is never what is tested:
 *   - the stack: the thread's stack made on LCT_NEW_CLIENT_THREAD (the
 *     library taken with GeodeUseLibrary), FloatInit/FloatExit nesting
 *     with the previous stack coming back, growing past its size,
 *     FloatSetStackPointer, FloatSetStackSize;
 *   - the entries of a routine (FloatComp, FLOATCOMP) being one routine;
 *   - push and pop of GEOS-80 numbers (bit patterns of the asm tables),
 *     IEEE 64 and 32 conversions, dwords and words and their range;
 *   - the arithmetic, DIV, MOD, rounding, factorial, the integer parts;
 *   - the transcendental functions against known values, and their errors
 *     (ln of a negative number, arcsin(2), 0^0, the factorial limit);
 *   - comparisons and the status word (FloatFSTSW);
 *   - the stack shuffling (roll, roll down, pick, rot);
 *   - the random numbers (seeded: the asm's generator, in integers);
 *   - FloatAsciiToFloat and FloatFloatToAscii_StdFormat;
 *   - the date and time numbers, and FloatFloatToAscii of the date and
 *     time formats.
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <math.h>   /* CInclude/math.h: the library's types */
#include <localize.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char math_geode[];
extern const unsigned long math_geode_size;
extern const unsigned char ui_geode[];
extern const unsigned long ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the entries (math.gp) */
enum {
    E_FLOATINIT = 0, E_FLOATEXIT = 1, E_FLOATSETSTACKSIZE = 2,
    E_FLOATMINUS1 = 3, E_FLOAT0 = 5, E_FLOATPOINT5 = 6, E_FLOAT1 = 7,
    E_FLOAT2 = 8, E_FLOAT10 = 10, E_FLOATABS = 14, E_FLOATADD = 15,
    E_FLOATARCCOS = 16, E_FLOATARCCOSH = 17, E_FLOATARCSIN = 18,
    E_FLOATARCSINH = 19, E_FLOATARCTAN = 20, E_FLOATARCTAN2 = 21,
    E_FLOATARCTANH = 22, E_FLOATCOMP_FAR = 24, E_FLOATCOS = 26,
    E_FLOATCOSH = 27, E_FLOATDEPTH = 28, E_FLOATDIV = 29,
    E_FLOATDIVIDE = 30, E_FLOATDIVIDE2 = 31, E_FLOATDROP = 33,
    E_FLOATDUP = 34, E_FLOATEPSILON = 36, E_FLOATEXP = 38,
    E_FLOATEXPONENTIAL = 39, E_FLOATFACTORIAL = 42, E_FLOATFRAC = 43,
    E_FLOATGETNUMDIGITSININTEGERPART = 44, E_FLOATINT = 46,
    E_FLOATINTFRAC = 47, E_FLOATINVERSE = 48, E_FLOATLG = 49,
    E_FLOATLN = 51, E_FLOATLN1PLUSX = 52, E_FLOATLOG = 55,
    E_FLOATMAX = 57, E_FLOATMIN = 58, E_FLOATMOD = 59,
    E_FLOATMULTIPLY = 60, E_FLOATMULTIPLY10 = 62, E_FLOATNEGATE = 63,
    E_FLOATOVER = 64, E_FLOATPI = 65, E_FLOATPUSHNUMBER_FAR = 69,
    E_FLOATRANDOM = 70, E_FLOATRANDOMN = 72, E_FLOATROT = 75,
    E_FLOATSIN = 77, E_FLOATSINH = 78, E_FLOATSQR = 79, E_FLOATSQRT = 80,
    E_FLOATSUB = 83, E_FLOATSWAP = 84, E_FLOATTAN = 85, E_FLOATTANH = 86,
    E_FLOAT10TOTHEX = 87, E_FLOATTRUNC = 88, E_FLOATFLOATTODWORD = 89,
    E_FLOATGETSTACKPOINTER = 91,
    E_FLOATGETDATENUMBER_FAR = 93, E_FLOATDATENUMBERGETYEAR = 94,
    E_FLOATDATENUMBERGETWEEKDAY = 96, E_FLOATTIMENUMBERGETHOUR = 100,
    E_FLOATTIMENUMBERGETMINUTES = 101, E_FLOATTIMENUMBERGETSECONDS = 102,
    E_FLOATASCIITOFLOAT = 108,
    E_FLOATFLOATTOASCII_STDFORMAT = 110,
    E_FLOATFLOATIEEE64TOASCII_STDFORMAT = 111, E_FLOATCOMP = 112,
    E_FLOATCOMPANDDROP = 113, E_FLOATCOMPESDI = 114, E_FLOATEQ0 = 115,
    E_FLOATLT0 = 116, E_FLOATGT0 = 117, E_FLOATPUSHNUMBER = 118,
    E_FLOATPOPNUMBER = 119, E_FLOATROUND = 120,
    E_FLOATSTRINGGETDATENUMBER = 121, E_FLOATSTRINGGETTIMENUMBER = 122,
    E_FLOATGEOS80TOIEEE64 = 126, E_FLOATGEOS80TOIEEE32 = 127,
    E_FLOATIEEE64TOGEOS80 = 128, E_FLOATIEEE32TOGEOS80 = 129,
    E_FLOATWORDTOFLOAT = 130, E_FLOATDWORDTOFLOAT = 131,
    E_FLOATGETDAYSINMONTH = 132, E_FLOATGETDATENUMBER = 133,
    E_FLOATGETTIMENUMBER = 134, E_FLOATDATENUMBERGETMONTHANDDAY = 135,
    E_FLOATSETSTACKPOINTER = 136, E_FLOATROLL = 137, E_FLOATROLLDOWN = 138,
    E_FLOATPICK = 139, E_FLOATFSTSW = 140, E_FLOATRANDOMIZE = 141,
    E_GETDATENUMBER = 188, E_GETDAYSINMONTH = 198,
    E_FLOATGENERATEFORMATSTR = 142, E_FLOATFORMATNUMBER = 143,
    E_FLOATFORMATNUMBER_C = 144, E_FLOATFORMATINIT = 145,
    E_FLOATFORMATINIT_C = 156,
    E_FLOATFLOATTOASCII = 201, E_FLOATFLOATTOUNSIGNED = 205,
    E_FLOATUNSIGNEDTOFLOAT = 206
};

static GeodeHandle lib;

static void *Entry(word n)
{
    void *p = ProcGetLibraryEntry(lib, n);

    CHECK(p != NULL);
    return p;
}

typedef void (*Op)(void);
#define OP(e) ((Op) Entry(e))
#define CALL(e) (OP(e)())

static void (*xFloatInit)(word, FloatStackType);
static void (*xIEEE64ToGeos80)(double *);
static void (*xGeos80ToIEEE64)(double *);
static word (*xPushNumber)(FloatNum *);
static word (*xPopNumber)(FloatNum *);
static word (*xDepth)(void);
static sword (*xComp)(void);

static void Push(double d)
{
    xIEEE64ToGeos80(&d);
}

static double Pop(void)
{
    double d = -12345.0;
    xGeos80ToIEEE64(&d);
    return d;
}

/* pops a number: 1 if it is the library's error (exponent 7fff) */
static int PopIsError(void)
{
    FloatNum n;
    xPopNumber(&n);
    return (n.F_exponent & 0x7fff) == 0x7fff;
}

static int Near(double a, double b, double eps)
{
    double d = a - b;
    if (d < 0)
	d = -d;
    if (b < 0)
	b = -b;
    return d <= eps * (b > 1 ? b : 1);
}

/* x op y, popped */
static double Bin(double x, double y, word e)
{
    Push(x);
    Push(y);
    CALL(e);
    return Pop();
}

static double Un(double x, word e)
{
    Push(x);
    CALL(e);
    return Pop();
}

#define EPS 1e-14

static void TestStack(void)
{
    double d;
    int i;

    /* LCT_NEW_CLIENT_THREAD made a stack for this thread */
    CHECK(xDepth() == 0);
    Push(1);
    Push(2);
    CHECK(xDepth() == 2);
    /* a second stack: the first comes back after FloatExit */
    xFloatInit(FP_MIN_STACK_ELEMENTS, FLOAT_STACK_ERROR);
    CHECK(xDepth() == 0);
    Push(7);
    CHECK(Pop() == 7);
    CALL(E_FLOATEXIT);
    CHECK(xDepth() == 2);
    CHECK(Pop() == 2 && Pop() == 1);
    /* a growing stack (25 numbers to start with) */
    for (i = 0; i < 100; i++)
	Push(i);
    CHECK(xDepth() == 100);
    CHECK(((int (*)(void)) Entry(E_FLOATGETSTACKPOINTER))() == 100);
    ((void (*)(word)) Entry(E_FLOATSETSTACKPOINTER))(10);
    CHECK(xDepth() == 10);
    d = Pop();
    CHECK(d == 9);
    ((void (*)(word)) Entry(E_FLOATSETSTACKPOINTER))(0);
    CHECK(xDepth() == 0);
    /* a wrapping stack drops the bottom half when full */
    xFloatInit(10, FLOAT_STACK_WRAP);
    for (i = 0; i < 11; i++)
	Push(i);
    CHECK(xDepth() == 6);
    CHECK(Pop() == 10 && Pop() == 9);
    ((void (*)(word)) Entry(E_FLOATSETSTACKSIZE))(40);
    for (i = 0; i < 30; i++)
	Push(i);
    CHECK(xDepth() == 34);
    CALL(E_FLOATEXIT);
    CHECK(xDepth() == 0);
}

static void TestNumbers(void)
{
    FloatNum n, ten10 = {0, 0, 0xf900, 0x9502, 0x4020};
    double d;
    float f;
    dword u;

    /* the far, C and internal entries are one routine */
    CHECK(Entry(E_FLOATCOMP) == Entry(E_FLOATCOMP_FAR));
    CHECK(Entry(E_FLOATPUSHNUMBER) == Entry(E_FLOATPUSHNUMBER_FAR));
    CHECK(Entry(E_FLOATFLOATTOASCII) != NULL);

    /* GEOS-80 bit patterns */
    CHECK(xPushNumber(&ten10) == 0);
    CHECK(Pop() == 1e10);
    Push(-1.5);
    xPopNumber(&n);
    CHECK(n.F_exponent == 0xbfff && n.F_mantissa_wd3 == 0xc000 &&
	  !n.F_mantissa_wd2 && !n.F_mantissa_wd1 && !n.F_mantissa_wd0);
    CALL(E_FLOATPI);
    xPopNumber(&n);
    CHECK(n.F_exponent == 0x4000 && n.F_mantissa_wd3 == 0xc90f &&
	  n.F_mantissa_wd2 == 0xdaa2 && n.F_mantissa_wd1 == 0x2168);
    CALL(E_FLOATMINUS1);
    CHECK(Pop() == -1);
    CALL(E_FLOATPOINT5);
    CHECK(Pop() == 0.5);
    /* popping an empty stack fails */
    CHECK(xDepth() == 0);

    /* IEEE 32 */
    f = 1.5f;
    ((void (*)(float *)) Entry(E_FLOATIEEE32TOGEOS80))(&f);
    CHECK(Pop() == 1.5);
    Push(-0.25);
    f = 0;
    ((void (*)(float *)) Entry(E_FLOATGEOS80TOIEEE32))(&f);
    memcpy(&u, &f, 4);
    CHECK(u == 0xbe800000u);

    /* integers */
    ((void (*)(sdword)) Entry(E_FLOATDWORDTOFLOAT))(-100000);
    CHECK(Pop() == -100000);
    ((void (*)(word)) Entry(E_FLOATWORDTOFLOAT))(0xffff);    /* signed */
    CHECK(Pop() == -1);
    ((void (*)(dword)) Entry(E_FLOATUNSIGNEDTOFLOAT))(4000000000u);
    CHECK(Pop() == 4000000000.0);
    Push(2.5);                          /* to nearest even */
    CHECK(((sdword (*)(void)) Entry(E_FLOATFLOATTODWORD))() == 2);
    Push(-3.5);
    CHECK(((sdword (*)(void)) Entry(E_FLOATFLOATTODWORD))() == -4);
    Push(-2147483648.0);
    CHECK(((sdword (*)(void)) Entry(E_FLOATFLOATTODWORD))() ==
	  (sdword) 0x80000000u);
    Push(2147483648.0);                 /* out of range */
    CHECK((dword) ((sdword (*)(void)) Entry(E_FLOATFLOATTODWORD))() ==
	  (0x80000000u | FLOAT_GEN_ERR));
    Push(3000000000.0);
    CHECK(((dword (*)(void)) Entry(E_FLOATFLOATTOUNSIGNED))() ==
	  3000000000u);
    CHECK(xDepth() == 0);

    /* 10^x */
    ((void (*)(sword)) Entry(E_FLOAT10TOTHEX))(15);
    CHECK(Pop() == 1e15);
    ((void (*)(sword)) Entry(E_FLOAT10TOTHEX))(-3);
    d = Pop();
    CHECK(Near(d, 1e-3, EPS));
}

static void TestArithmetic(void)
{
    CHECK(Bin(2, 3, E_FLOATADD) == 5);
    CHECK(Bin(2, 3, E_FLOATSUB) == -1);
    CHECK(Bin(6, 7, E_FLOATMULTIPLY) == 42);
    CHECK(Bin(7, 2, E_FLOATDIVIDE) == 3.5);
    CHECK(Bin(7, 2, E_FLOATDIV) == 3);
    CHECK(Bin(-7, 2, E_FLOATDIV) == -3);
    CHECK(Bin(17, 5, E_FLOATMOD) == 2);
    CHECK(Bin(-17, 5, E_FLOATMOD) == -2);
    CHECK(Bin(1000, 7, E_FLOATMOD) == 6);
    Push(5);
    Push(0);
    CALL(E_FLOATMOD);
    CHECK(PopIsError());
    /* division by zero gives infinity with the sign of both */
    Push(-1);
    Push(0);
    CALL(E_FLOATDIVIDE);
    {
	FloatNum n;
	xPopNumber(&n);
	CHECK(n.F_exponent == 0xffff && n.F_mantissa_wd3 == 0x8000);
    }
    CHECK(Un(3, E_FLOATDIVIDE2) == 1.5);
    CHECK(Un(3, E_FLOATMULTIPLY10) == 30);
    CHECK(Un(4, E_FLOATINVERSE) == 0.25);
    CHECK(Un(4, E_FLOATNEGATE) == -4);
    CHECK(Un(-4, E_FLOATABS) == 4);
    CHECK(Un(-7.5, E_FLOATINT) == -8);
    CHECK(Un(7.5, E_FLOATINT) == 7);
    CHECK(Un(-7.5, E_FLOATTRUNC) == -7);
    CHECK(Un(-7.25, E_FLOATFRAC) == -0.25);
    Push(-7.25);
    CALL(E_FLOATINTFRAC);
    CHECK(Pop() == -0.25 && Pop() == -7);
    Push(2.345);
    ((void (*)(byte)) Entry(E_FLOATROUND))(2);
    CHECK(Near(Pop(), 2.35, EPS));
    Push(-2.5);
    ((void (*)(byte)) Entry(E_FLOATROUND))(0);
    CHECK(Pop() == -3);
    CHECK(Un(10, E_FLOATFACTORIAL) == 3628800);
    CHECK(Un(0, E_FLOATFACTORIAL) == 1);
    Push(2000);
    CALL(E_FLOATFACTORIAL);
    CHECK(PopIsError());
    CHECK(Bin(3, 5, E_FLOATMIN) == 3);
    CHECK(Bin(3, 5, E_FLOATMAX) == 5);
    Push(123456.7);
    CHECK(((word (*)(void)) Entry(E_FLOATGETNUMDIGITSININTEGERPART))() == 6);
    Push(1);
    CALL(E_FLOATEPSILON);
    /* the last bit of the 64-bit mantissa */
    CHECK(Pop() == 1.0 / 9223372036854775808.0);
    CHECK(Pop() == 1);
    CHECK(xDepth() == 0);
}

static void TestTranscendental(void)
{
    const double pi = 3.14159265358979323846, e = 2.71828182845904523536;

    CHECK(Un(2, E_FLOATSQRT) == 1.4142135623730951 ||
	  Near(Un(2, E_FLOATSQRT), 1.4142135623730951, EPS));
    CHECK(Un(144, E_FLOATSQRT) == 12);
    CHECK(Un(0.25, E_FLOATSQRT) == 0.5);
    CHECK(Un(3, E_FLOATSQR) == 9);
    Push(-1);
    CALL(E_FLOATSQRT);
    CHECK(PopIsError());
    CHECK(Near(Un(pi / 6, E_FLOATSIN), 0.5, EPS));
    CHECK(Near(Un(-pi / 2, E_FLOATSIN), -1, EPS));
    CHECK(Near(Un(10, E_FLOATSIN), -0.54402111088936981, EPS));
    CHECK(Near(Un(pi / 3, E_FLOATCOS), 0.5, EPS));
    CHECK(Near(Un(pi, E_FLOATCOS), -1, EPS));
    CHECK(Near(Un(pi / 4, E_FLOATTAN), 1, EPS));
    CHECK(Near(Un(-1, E_FLOATTAN), -1.5574077246549023, EPS));
    CHECK(Near(Un(0.5, E_FLOATARCSIN), pi / 6, EPS));
    CHECK(Near(Un(-0.9, E_FLOATARCSIN), -1.1197695149986342, EPS));
    CHECK(Near(Un(0.5, E_FLOATARCCOS), pi / 3, EPS));
    Push(2);
    CALL(E_FLOATARCSIN);
    CHECK(PopIsError());
    CHECK(Near(Un(1, E_FLOATARCTAN), pi / 4, EPS));
    CHECK(Near(Un(-10, E_FLOATARCTAN), -1.4711276743037347, EPS));
    /* ( X Y -- angle ) */
    CHECK(Near(Bin(1, 1, E_FLOATARCTAN2), pi / 4, EPS));
    CHECK(Near(Bin(-1, 1, E_FLOATARCTAN2), 3 * pi / 4, EPS));
    CHECK(Near(Bin(-1, -1, E_FLOATARCTAN2), -3 * pi / 4, EPS));
    CHECK(Near(Bin(0, -2, E_FLOATARCTAN2), -pi / 2, EPS));
    CHECK(Near(Bin(-3, 0, E_FLOATARCTAN2), pi, EPS));
    CHECK(Near(Un(1, E_FLOATEXP), e, EPS));
    CHECK(Near(Un(-2.5, E_FLOATEXP), 0.0820849986238988, EPS));
    CHECK(Un(0, E_FLOATEXP) == 1);
    CHECK(Near(Un(e, E_FLOATLN), 1, EPS));
    CHECK(Near(Un(0.001, E_FLOATLN), -6.9077552789821368, EPS));
    CHECK(Near(Un(1000, E_FLOATLOG), 3, EPS));
    CHECK(Un(1024, E_FLOATLG) == 10);
    CHECK(Near(Un(1e-10, E_FLOATLN1PLUSX), 1e-10, EPS));
    CHECK(Near(Un(-0.5, E_FLOATLN1PLUSX), -0.69314718055994531, EPS));
    Push(-1);
    CALL(E_FLOATLN);
    CHECK(PopIsError());
    CHECK(Near(Bin(2, 10, E_FLOATEXPONENTIAL), 1024, EPS));
    CHECK(Near(Bin(-2, 3, E_FLOATEXPONENTIAL), -8, EPS));
    CHECK(Near(Bin(9, 0.5, E_FLOATEXPONENTIAL), 3, EPS));
    Push(0);
    Push(0);
    CALL(E_FLOATEXPONENTIAL);
    CHECK(PopIsError());
    Push(-2);
    Push(0.5);
    CALL(E_FLOATEXPONENTIAL);
    CHECK(PopIsError());
    CHECK(Near(Un(1, E_FLOATSINH), 1.1752011936438014, EPS));
    CHECK(Near(Un(1, E_FLOATCOSH), 1.5430806348152437, EPS));
    CHECK(Near(Un(0.5, E_FLOATTANH), 0.46211715726000974, EPS));
    CHECK(Near(Un(1, E_FLOATARCSINH), 0.88137358701954303, EPS));
    CHECK(Near(Un(2, E_FLOATARCCOSH), 1.3169578969248166, EPS));
    CHECK(Near(Un(0.5, E_FLOATARCTANH), 0.54930614433405489, EPS));
    Push(1);
    CALL(E_FLOATARCTANH);
    CHECK(PopIsError());
    CHECK(xDepth() == 0);
}

static void TestCompare(void)
{
    FloatNum n;

    Push(1);
    Push(2);
    CHECK(xComp() == -1);
    CHECK(((word (*)(void)) Entry(E_FLOATFSTSW))() == 0x9700);
    CHECK(((sword (*)(void)) Entry(E_FLOATCOMPANDDROP))() == -1);
    CHECK(xDepth() == 0);
    Push(-3);
    Push(-3);
    CHECK(((sword (*)(void)) Entry(E_FLOATCOMPANDDROP))() == 0);
    CHECK(((word (*)(void)) Entry(E_FLOATFSTSW))() == 0x4600);
    Push(5);
    Push(-5);
    CHECK(((sword (*)(void)) Entry(E_FLOATCOMPANDDROP))() == 1);
    /* cmp *number, X */
    Push(2);
    n.F_mantissa_wd0 = n.F_mantissa_wd1 = n.F_mantissa_wd2 = 0;
    n.F_mantissa_wd3 = 0xc000;          /* 3 */
    n.F_exponent = 0x4000;
    CHECK(((sword (*)(FloatNum *)) Entry(E_FLOATCOMPESDI))(&n) == 1);
    CHECK(Pop() == 2);
    Push(0.0);
    CHECK(((word (*)(void)) Entry(E_FLOATEQ0))() == 1);
    /* as the original, -0.0 comes in as -2^-1023 (FloatIEEE64ToGeos80) */
    Push(-0.0);
    CHECK(((word (*)(void)) Entry(E_FLOATEQ0))() == 0);
    Push(-1);
    CHECK(((word (*)(void)) Entry(E_FLOATLT0))() == 1);
    Push(1);
    CHECK(((word (*)(void)) Entry(E_FLOATGT0))() == 1);
    CHECK(xDepth() == 0);
}

static void TestShuffle(void)
{
    int i;
    for (i = 1; i <= 5; i++)
	Push(i);                        /* 1 2 3 4 5 */
    ((void (*)(word)) Entry(E_FLOATROLL))(4);       /* 1 3 4 5 2 */
    CHECK(Pop() == 2);
    ((void (*)(word)) Entry(E_FLOATROLLDOWN))(3);   /* 1 5 3 4 */
    CHECK(Pop() == 4 && Pop() == 3 && Pop() == 5);
    Push(2);
    Push(3);                            /* 1 2 3 */
    CALL(E_FLOATROT);                   /* 2 3 1 */
    CHECK(Pop() == 1);
    ((void (*)(word)) Entry(E_FLOATPICK))(2);       /* 2 3 2 */
    CHECK(Pop() == 2);
    CALL(E_FLOATOVER);                  /* 2 3 2 */
    CALL(E_FLOATSWAP);                  /* 2 2 3 */
    CHECK(Pop() == 3);
    CALL(E_FLOATDUP);
    CALL(E_FLOATDROP);
    CHECK(Pop() == 2 && Pop() == 2);
    CHECK(xDepth() == 0);
}

/*
 * the asm's generator: x = (x * a + 1) mod 2^32, a = 00e6002dh as the asm
 * loaded RANDOM_A (see FloatRandom in floatHigh.c)
 */
static void TestRandom(void)
{
    dword x = 12345;
    double r;
    int i;

    ((void (*)(RandomGenInitFlags, dword)) Entry(E_FLOATRANDOMIZE))
	(RGIF_USE_SEED, 12345);
    for (i = 0; i < 3; i++)
	x = x * 0x00e6002du + 1;
    for (i = 0; i < 5; i++) {
	x = x * 0x00e6002du + 1;
	CALL(E_FLOATRANDOM);
	r = Pop();
	CHECK(r == x / 4294967296.0);
    }
    for (i = 0; i < 50; i++) {
	Push(6);
	CALL(E_FLOATRANDOMN);
	r = Pop();
	CHECK(r >= 0 && r < 6 && r == (int) r);
    }
    ((void (*)(RandomGenInitFlags, dword)) Entry(E_FLOATRANDOMIZE))
	(RGIF_GENERATE_SEED, 0);
    CALL(E_FLOATRANDOM);
    r = Pop();
    CHECK(r >= 0 && r < 1);
    Push(0);
    CALL(E_FLOATRANDOMN);
    CHECK(PopIsError());
    CHECK(xDepth() == 0);
}

static void TestAscii(void)
{
    Boolean (*a2f)(word, word, void *, void *) =
	(Boolean (*)(word, word, void *, void *)) Entry(E_FLOATASCIITOFLOAT);
    word (*f2a)(char *, FloatNum *, FloatFloatToAsciiFormatFlags, word,
		word) = (word (*)(char *, FloatNum *,
				  FloatFloatToAsciiFormatFlags, word, word))
	Entry(E_FLOATFLOATTOASCII_STDFORMAT);
    FloatNum n;
    char buf[FLOAT_TO_ASCII_HUGE_BUF_LEN];
    double d;

    CHECK(!a2f(FAF_PUSH_RESULT, 40, "  -1,234.5e2", NULL));
    CHECK(Pop() == -123450);
    CHECK(!a2f(FAF_PUSH_RESULT, 40, "0.001", NULL));
    CHECK(Near(Pop(), 0.001, EPS));
    CHECK(!a2f(FAF_PUSH_RESULT, 40, "25E-1", NULL));
    CHECK(Pop() == 2.5);
    CHECK(!a2f(FAF_PUSH_RESULT, 3, "12345", NULL));  /* 3 chars */
    CHECK(Pop() == 123);
    CHECK(a2f(FAF_PUSH_RESULT, 40, "12x", NULL));    /* error */
    CHECK(Pop() == 12);
    CHECK(a2f(FAF_PUSH_RESULT, 40, "1e9999", NULL)); /* exponent limit */
    (void) Pop();
    CHECK(!a2f(FAF_STORE_NUMBER, 40, "0.5", &n));
    CHECK(n.F_exponent == 0x3ffe && n.F_mantissa_wd3 == 0x8000);
    CHECK(xDepth() == 0);

    Push(3.14159);
    d = 0;
    CHECK(f2a(buf, NULL, 0, 15, 3) == 5);
    CHECK(strcmp(buf, "3.142") == 0);
    Push(-1234567.5);
    (void) f2a(buf, NULL, FFAF_USE_COMMAS, 15, 1);
    CHECK(strcmp(buf, "-1,234,567.5") == 0);
    Push(1.5e20);
    (void) f2a(buf, NULL, FFAF_SCIENTIFIC, 15, 2);
    CHECK(strcmp(buf, "1.50E+20") == 0);
    Push(-1);
    CALL(E_FLOATLN);                    /* an error */
    (void) f2a(buf, NULL, 0, 15, 2);
    CHECK(strcmp(buf, "error") == 0);
    d = 0.125;
    {
	IEEE64FloatNum i64;
	memcpy(&i64, &d, sizeof d);
	(void) ((word (*)(char *, IEEE64FloatNum,
			  FloatFloatToAsciiFormatFlags, word, word))
		Entry(E_FLOATFLOATIEEE64TOASCII_STDFORMAT))(buf, i64, 0, 15, 3);
	CHECK(strcmp(buf, "0.125") == 0);
    }
    CHECK(xDepth() == 0);
}

/* the date and time numbers (floatDateTime.c) and FloatFloatToAscii of
 * the date and time formats; the kernel's default (US) formats */
static void TestDateTime(void)
{
    FloatErrorType (*getDate)(word, byte, byte) =
	(FloatErrorType (*)(word, byte, byte)) Entry(E_FLOATGETDATENUMBER);
    FloatErrorType (*getTime)(byte, byte, byte) =
	(FloatErrorType (*)(byte, byte, byte)) Entry(E_FLOATGETTIMENUMBER);
    word (*getYear)(void) = (word (*)(void)) Entry(E_FLOATDATENUMBERGETYEAR);
    void (*getMD)(byte *, byte *) = (void (*)(byte *, byte *))
	Entry(E_FLOATDATENUMBERGETMONTHANDDAY);
    byte (*daysIn)(word, byte) = (byte (*)(word, byte))
	Entry(E_FLOATGETDAYSINMONTH);
    word (*strDate)(char *) = (word (*)(char *))
	Entry(E_FLOATSTRINGGETDATENUMBER);
    word (*strTime)(char *) = (word (*)(char *))
	Entry(E_FLOATSTRINGGETTIMENUMBER);
    word (*f2a)(FFA_stackFrame *, char *, FloatNum *) =
	(word (*)(FFA_stackFrame *, char *, FloatNum *))
	Entry(E_FLOATFLOATTOASCII);
    FFA_stackFrame fr;
    FloatNum n;
    char buf[FLOAT_TO_ASCII_HUGE_BUF_LEN];
    byte m = 0, d = 0;

    /* the entries of a routine are one */
    CHECK(Entry(E_FLOATGETDATENUMBER) == Entry(E_FLOATGETDATENUMBER_FAR));
    CHECK(Entry(E_FLOATGETDATENUMBER) == Entry(E_GETDATENUMBER));
    CHECK(Entry(E_FLOATGETDAYSINMONTH) == Entry(E_GETDAYSINMONTH));

    CHECK(getDate(1900, 1, 1) == 0 && Pop() == 1);
    CHECK(getDate(1990, 1, 1) == 0 && Pop() == 32873);
    CHECK(getDate(2000, 2, 29) == 0 && Pop() == 36584);
    CHECK(getDate(2000, 3, 1) == 0 && Pop() == 36585);
    CHECK(getDate(2099, 12, 31) == 0 && Pop() == 73049);
    CHECK(getDate(1900, 2, 29) == FLOAT_GEN_ERR);   /* no leap year */
    CHECK(getDate(2100, 1, 1) == FLOAT_GEN_ERR);
    CHECK(getDate(1999, 13, 1) == FLOAT_GEN_ERR);
    CHECK(getDate(1999, 4, 31) == FLOAT_GEN_ERR);
    CHECK(xDepth() == 0);
    CHECK(daysIn(2000, 2) == 29 && daysIn(1900, 2) == 28 &&
	  daysIn(2004, 2) == 29 && daysIn(1999, 12) == 31);

    Push(36584.7);
    CHECK(getYear() == 2000);
    Push(73049);
    CHECK(getYear() == 2099);
    Push(73050);
    CHECK(getYear() == FLOAT_GEN_ERR);
    Push(0);
    CHECK(getYear() == FLOAT_GEN_ERR);
    Push(36584);
    getMD(&m, &d);
    CHECK(m == 2 && d == 29);
    Push(32873 + 364);
    getMD(&m, &d);
    CHECK(m == 12 && d == 31);
    Push(1);                            /* Monday: 2 (Sunday is 1) */
    CALL(E_FLOATDATENUMBERGETWEEKDAY);
    CHECK(Pop() == 2);
    Push(36525.9);                      /* Jan 1, 2000: a Saturday */
    CALL(E_FLOATDATENUMBERGETWEEKDAY);
    CHECK(Pop() == 7);
    CHECK(xDepth() == 0);

    CHECK(getTime(12, 0, 0) == 0 && Pop() == 0.5);
    CHECK(getTime(18, 30, 15) == 0 &&
	  Near(Pop(), (18 * 3600 + 30 * 60 + 15) / 86400.0, EPS));
    CHECK(getTime(24, 0, 0) == FLOAT_GEN_ERR);
    CHECK(getTime(1, 60, 0) == FLOAT_GEN_ERR);
    Push(36584 + (13 * 3600 + 45 * 60 + 30) / 86400.0);
    CALL(E_FLOATDUP);
    CALL(E_FLOATDUP);
    CALL(E_FLOATTIMENUMBERGETHOUR);
    CHECK(Pop() == 13);
    CALL(E_FLOATTIMENUMBERGETMINUTES);
    CHECK(Pop() == 45);
    CALL(E_FLOATTIMENUMBERGETSECONDS);
    CHECK(Near(Pop(), 30, 1e-6));
    CHECK(xDepth() == 0);

    CHECK(strDate("1/2/90") == DTF_SHORT && Pop() == 32874);
    /* (the kernel's default long date has the day's suffix) */
    CHECK(strDate("January 2nd, 1990") == DTF_LONG_NO_WEEKDAY &&
	  Pop() == 32874);
    CHECK(strDate("2/30/90") == 0xffff);
    CHECK(strDate("hello") == 0xffff);
    CHECK(strTime("hello") == 0xffff);
    CHECK(strTime("6:30:15 PM") == 0 &&
	  Near(Pop(), (18 * 3600 + 30 * 60 + 15) / 86400.0, EPS));
    CHECK(strTime("18:30") == 0 &&
	  Near(Pop(), (18 * 3600 + 30 * 60) / 86400.0, EPS));
    CHECK(xDepth() == 0);

    /* FloatFloatToAscii of a date and a time number */
    memset(&fr, 0, sizeof fr);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_LONG;
    Push(32874.5);
    xPopNumber(&n);
    CHECK(f2a(&fr, buf, &n) == strlen(buf));
    printf("long date: \"%s\"\n", buf);
    CHECK(strcmp(buf, "Tuesday, January 2nd, 1990") == 0);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_SHORT;
    (void) f2a(&fr, buf, &n);
    CHECK(strcmp(buf, "1/2/90") == 0);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_HMS;
    (void) f2a(&fr, buf, &n);
    CHECK(strcmp(buf, "12:00:00 PM") == 0);
    Push(0.75);
    xPopNumber(&n);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_HM_24HOUR;
    (void) f2a(&fr, buf, &n);
    CHECK(strcmp(buf, "18:00") == 0);
    /* no date (0) and no time (negative): "error", 0 characters */
    Push(0);
    xPopNumber(&n);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_LONG;
    CHECK(f2a(&fr, buf, &n) == 0 && strcmp(buf, "error") == 0);
    Push(-0.5);
    xPopNumber(&n);
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | FFDT_FROM_ADDR | DTF_HMS;
    CHECK(f2a(&fr, buf, &n) == 0 && strcmp(buf, "error") == 0);
    /* the date in the frame */
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_dateTimeFlags =
	FFAF_FLOAT_RESERVED | DTF_MD_LONG_NO_WEEKDAY;
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_year = 1999;
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_month = 12;
    fr.FFA_dateTime.FFA_dateTimeParams.FFA_day = 31;
    (void) f2a(&fr, buf, NULL);
    printf("frame date: \"%s\"\n", buf);
    CHECK(strcmp(buf, "December 31st") == 0);
    CHECK(xDepth() == 0);
}

/* the formats without their controller: FloatFormatNumber of the
 * pre-defined formats, FloatGenerateFormatStr */
static void TestFormats(void)
{
    word (*fmtNum)(word, VMBlockHandle, VMFileHandle, FloatNum *, char *) =
	(word (*)(word, VMBlockHandle, VMFileHandle, FloatNum *, char *))
	Entry(E_FLOATFORMATNUMBER);
    void (*genStr)(FFA_stackFrame *, char *, Boolean) =
	(void (*)(FFA_stackFrame *, char *, Boolean))
	Entry(E_FLOATGENERATEFORMATSTR);
    FloatNum n;
    FFA_stackFrame fr;
    char buf[FLOAT_TO_ASCII_HUGE_BUF_LEN];

    CHECK(Entry(E_FLOATFORMATNUMBER) == Entry(E_FLOATFORMATNUMBER_C));
    CHECK(Entry(E_FLOATFORMATINIT) == Entry(E_FLOATFORMATINIT_C));
#define FMT(token, d, s) \
    do { \
	Push(d); \
	xPopNumber(&n); \
	buf[0] = 0; \
	(void) fmtNum((token), 0, 0, &n, buf); \
	printf("format 0x%x of %g: \"%s\"\n", (token), (double) (d), buf); \
	CHECK(strcmp(buf, (s)) == 0); \
    } while (0)
    FMT(FORMAT_ID_FIXED, 1234.567, "1234.57");
    FMT(FORMAT_ID_FIXED_WITH_COMMAS, 1234.567, "1,234.57");
    FMT(FORMAT_ID_FIXED_INTEGER, 1234.567, "1235");
    /* (the positive trailer of currency is a space: the parentheses of
     * the negative numbers line up) */
    FMT(FORMAT_ID_CURRENCY_WITH_COMMAS, 1234.567, "$1,234.57 ");
    FMT(FORMAT_ID_CURRENCY, -0.567, "($0.57)");
    FMT(FORMAT_ID_PERCENTAGE, 0.5, "50.00%");
    FMT(FORMAT_ID_THOUSANDS, 1234567.0, "1234.57");
    FMT(FORMAT_ID_DATE_SHORT, 32874.0, "1/2/90");
    FMT(FORMAT_ID_TIME_HM_24HR, 0.75, "18:00");
#undef FMT
    CHECK(xDepth() == 0);

    /* the format string of Fixed With Commas, positive and negative */
    memset(&fr, 0, sizeof(fr));
    fr.FFA_float.FFA_params.formatFlags = FFAF_USE_COMMAS;
    fr.FFA_float.FFA_params.decimalLimit = 2;
    fr.FFA_float.FFA_params.totalDigits = 15;
    strcpy(fr.FFA_float.FFA_params.preNegative, "-");
    genStr(&fr, buf, TRUE);
    printf("format string: \"%s\"\n", buf);
    CHECK(strcmp(buf, "#,##0.00") == 0);
    genStr(&fr, buf, FALSE);
    printf("format string: \"%s\"\n", buf);
    CHECK(strcmp(buf, "-#,##0.00") == 0);
    fr.FFA_float.FFA_params.decimalOffset = (byte) -3;
    genStr(&fr, buf, TRUE);
    CHECK(strcmp(buf, "#,##0.00 >> 3") == 0);
    CHECK(xDepth() == 0);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "MATHTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    /* math.geo imports the ui library (its float format controller) */
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("math.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("math.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    xFloatInit = (void (*)(word, FloatStackType)) Entry(E_FLOATINIT);
    xIEEE64ToGeos80 = (void (*)(double *)) Entry(E_FLOATIEEE64TOGEOS80);
    xGeos80ToIEEE64 = (void (*)(double *)) Entry(E_FLOATGEOS80TOIEEE64);
    xPushNumber = (word (*)(FloatNum *)) Entry(E_FLOATPUSHNUMBER);
    xPopNumber = (word (*)(FloatNum *)) Entry(E_FLOATPOPNUMBER);
    xDepth = (word (*)(void)) Entry(E_FLOATDEPTH);
    xComp = (sword (*)(void)) Entry(E_FLOATCOMP);

    TestStack();
    TestNumbers();
    TestArithmetic();
    TestTranscendental();
    TestCompare();
    TestShuffle();
    TestRandom();
    TestAscii();
    TestDateTime();
    TestFormats();

    GeodeFreeLibrary(lib);
    printf("%s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
