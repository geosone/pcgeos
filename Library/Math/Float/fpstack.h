/*
 * fpstack.h -- the floating point stack of the math library and the
 * internal routines on it (the near routines of the asm files of Library/Math/Float).
 *
 * GEOS-80 numbers (FloatNum, 10 bytes: 4 mantissa words + sign/exponent
 * word, bias 0x3fff, explicit integer bit) have the layout of the x87
 * 80-bit extended format.  The stack holds IEEE `double` values (FpValue):
 * the same on every host and compiler (x86, arm64, armhf; GCC, Clang, Open
 * Watcom), as agreed for the port (PLAN.md, upstream #1239).  FloatNum is
 * converted bit by bit, never by copying bytes, so the host's `long double`
 * (80, 64 or 128 bits) does not matter.  No host math library is used.
 *
 * Consequences of double: 53-bit mantissa (15-17 significant digits) and
 * the range of double; GEOS-80 numbers beyond it become +/-inf or 0.
 *
 * Two builds of the same sources:
 *  - the geode (math.geo): one stack per thread in a GEOS memory block,
 *    its handle in thread-private words (floatStack.c), the C interface of
 *    CInclude/math.h;
 *  - FP_STANDALONE (the static library geos_math_float): no kernel, one
 *    fixed stack per host thread; for test_ffa, which also runs in the
 *    Open Watcom dos32 build that builds no geodes.
 */
#ifndef FPSTACK_H
#define FPSTACK_H

#include <stdint.h>

#ifdef FP_STANDALONE
/* plain C calls (Open Watcom knows _pascal as its own) */
#undef _pascal
#define _pascal

typedef uint8_t  byte;
typedef int8_t   sbyte;
typedef uint16_t word;
typedef int16_t  sword;
typedef uint32_t dword;
typedef int32_t  sdword;
typedef uint16_t Boolean;
typedef byte     ByteEnum;
typedef byte     ByteFlags;
typedef word     WordFlags;

/* In-memory GEOS-80 layout (math.h: FloatNumStruct). */
typedef struct {
    word F_mantissa_wd0;
    word F_mantissa_wd1;
    word F_mantissa_wd2;
    word F_mantissa_wd3;
    word F_exponent;          /* bit 15 = sign, bits 0-14 = biased exponent */
} FloatNum;

typedef ByteEnum FloatErrorType;
#define FLOAT_POS_INFINITY 250
#define FLOAT_NEG_INFINITY 251
#define FLOAT_GEN_ERR      252

typedef ByteEnum FloatStackType;
#define FLOAT_STACK_GROW  0
#define FLOAT_STACK_WRAP  1
#define FLOAT_STACK_ERROR 2

typedef ByteFlags RandomGenInitFlags;
#define RGIF_USE_SEED      0x80
#define RGIF_GENERATE_SEED 0x40

#define DECIMAL_EXPONENT_UPPER_LIMIT 4932
#define DECIMAL_EXPONENT_LOWER_LIMIT (-4932)
#define FACTORIAL_LIMIT              1754
#define DECIMAL_PRECISION            15

/* the C interface of CInclude/math.h that the standalone build has */
word  FloatPushNumber(FloatNum *number);
word  FloatPopNumber(FloatNum *number);
void  FloatRoll(word num);
void  FloatRollDown(word num);
void  FloatPick(word num);
void  FloatSwap(void);
void  FloatOver(void);
void  FloatRot(void);
void  FloatDup(void);
void  FloatDrop(void);
word  FloatDepth(void);
sword FloatComp(void);
sword FloatCompAndDrop(void);
sword FloatCompESDI(FloatNum *number);
word  FloatEq0(void);
word  FloatLt0(void);
word  FloatGt0(void);
void  FloatDwordToFloat(sdword num);
void  FloatWordToFloat(word num);
void  FloatUnsignedToFloat(dword num);
void  Float0(void);
void  Float1(void);
void  FloatMinus1(void);
void  FloatMinusPoint5(void);
void  FloatPoint5(void);
void  Float2(void);
void  Float5(void);
void  Float10(void);
void  Float3600(void);
void  Float16384(void);
void  Float86400(void);
void  FloatPi(void);
void  FloatPiDiv2(void);
void  FloatLn2(void);
void  FloatLn10(void);
void  FloatLg10(void);
void  FloatSqrt2(void);
void  FloatAbs(void);
void  FloatAdd(void);
void  FloatSub(void);
void  FloatNegate(void);
void  FloatMultiply(void);
void  FloatMultiply2(void);
void  FloatMultiply10(void);
void  FloatDivide(void);
void  FloatDivide2(void);
void  FloatDivide10(void);
void  FloatDIV(void);
void  FloatMod(void);
void  FloatInverse(void);
void  FloatEpsilon(void);
void  FloatTrunc(void);
void  FloatInt(void);
void  FloatIntFrac(void);
void  FloatFrac(void);
void  FloatRound(byte numDecimalPlaces);
void  FloatFactorial(void);
void  FloatMin(void);
void  FloatMax(void);
void  Float10ToTheX(sword exponent);
void  FloatSqr(void);
void  FloatSqrt(void);
void  FloatLn(void);
void  FloatLn1plusX(void);
void  FloatLog(void);
void  FloatLg(void);
void  FloatExp(void);
void  FloatExponential(void);
void  FloatSin(void);
void  FloatCos(void);
void  FloatTan(void);
void  FloatArcSin(void);
void  FloatArcCos(void);
void  FloatArcTan(void);
void  FloatArcTan2(void);
void  FloatSinh(void);
void  FloatCosh(void);
void  FloatTanh(void);
void  FloatArcSinh(void);
void  FloatArcCosh(void);
void  FloatArcTanh(void);
void  FloatRandom(void);
void  FloatRandomN(void);
void  FloatRandomize(RandomGenInitFlags rgiflag, dword seed);

#else  /* the geode */

#include <geos.h>
#include <math.h>   /* CInclude/math.h, GEOS_PORT32 */

#endif

typedef double FpValue;       /* one element of the float stack */

/* ---- floatStack.c: the stack ---- */
void    FpReset(void);              /* empty the stack */
int     FpDepth(void);
int     FloatPushValue(FpValue x);    /* 0 if the stack is full */
FpValue FloatPopValue(void);
FpValue FloatTopValue(void);
FpValue *FpElement(int n);          /* n = 1: the top; NULL if not there */
void    FloatIncSP(int count);      /* drop count numbers */

/* GEOS-80 <-> double, bit by bit (round to nearest even) */
FpValue FromFloatNum(const FloatNum *n);
void    ToFloatNum(FpValue x, FloatNum *n);

/* bit level helpers in place of the host's libm */
uint64_t FpBits(FpValue x);
FpValue  FpFromBits(uint64_t u);
int      fp_signbit(FpValue x);
FpValue  FpAbs(FpValue x);
FpValue  FpTrunc(FpValue x);        /* toward zero, exact */
FpValue  FpScale(FpValue x, int n); /* x * 2^n, exact unless it over/underflows */
uint64_t FpRoundShift(uint64_t m, int sh); /* m >> sh, nearest even */
int      FloatIsNoNAN1Value(FpValue x);    /* no infinity or NaN */

/* ---- floatLow.c ---- */
int     FloatSign(void);            /* -1 / 0 / +1, X unchanged */
int     FloatSignExponent(void);    /* the exponent word, X unchanged */
int     FloatIsNoNAN1(void);        /* 1 if top is no error (exp != 7fff) */
int     FloatIsNoNAN2(void);        /* 1 if neither of the two; else keeps one */
int     FloatExpFrac(void);         /* X -> X scaled into [1,2); its exponent */
void    Float2Scale(int n);
int     FpFloatToDword(dword *result);      /* pops; 1 = carry (range) */
int     FpFloatToUnsigned(dword *result);
void    FpGeos80ToIEEE64(double *num);      /* pops */
int     FpGeos80ToIEEE64Carry(double *num);
void    FpIEEE64ToGeos80(const double *num);
dword   FpGeos80ToIEEE32(void);             /* pops */
void    FpIEEE32ToGeos80(dword num);
void    PushFPNum(const FloatNum *n);
word    FloatGetDecimalSeperator(void);
word    FloatGetThousandsSeperator(void);

/* ---- floatFixed.c ---- */
int     FloatIsInfinity(char *signChar);    /* 1 if +/-inf; '+'/'-' */
int     FpCompare(FpValue x1, FpValue x2);  /* cmp x1, x2: -1 / 0 / 1 */

/* ---- floatConstants.c ---- */
void    FloatErr(void);
void    FloatMinus16382(void);

/* ---- floatEC.c (geode) ---- */
void    FloatCheckNArgs(int n);
void    FloatCheckLegalDecimalExponent(int exponent);

/* ---- the routines that report through a FloatStackVars field ---- */
void    FpSetStatus(word status);
word    FpGetStatus(void);
int64_t *FpRandomX(void);           /* random number state */

#endif
