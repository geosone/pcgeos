/*
 * mathref_cases.h -- the cases of the math library reference: the same
 * code runs in GeosRef/mathref.goc on the 16-bit original (with its
 * software floating point, no coprocessor library) and in test_mathref.c
 * on the C port, and both print the same lines.  The port must give
 * exactly the reference lines (GeosRef/mathref.txt).
 *
 * The arguments come from a fixed pseudo random sequence and a table of
 * special numbers; only 16- and 32-bit integers are used, so the file
 * compiles as 16-bit GEOS C too.
 *
 * Each line: case name, index, then the numbers left on the float stack
 * (top first) as exponent:mantissa in hex, or the integer, string or
 * IEEE result of the routine.
 *
 * The includer provides  static void put(const char *s)  (one line at a
 * time, without the line end) and the declarations of the math library.
 */

#ifdef GEOS_PORT32
#define MR_UNSIGNED_TO_FLOAT FloatUnsignedToFloat
#define MR_FLOAT_TO_UNSIGNED FloatFloatToUnsigned
#elif defined(FP_STANDALONE)
#define MR_UNSIGNED_TO_FLOAT FloatUnsignedToFloat
#define MR_FLOAT_TO_UNSIGNED FloatFloatToUnsigned
#else
/* the 16-bit math.h misspells them (FloatUnsigedToFloat); the library
 * exports FLOATUNSIGNEDTOFLOAT and FLOATFLOATTOUNSIGNED */
extern void _pascal FloatUnsignedToFloat(dword num);
extern dword _pascal FloatFloatToUnsigned(void);
#define MR_UNSIGNED_TO_FLOAT FloatUnsignedToFloat
#define MR_FLOAT_TO_UNSIGNED FloatFloatToUnsigned
#endif

/* ---- the pseudo random sequence (xorshift32) ---- */

static dword mrState;

static void MrSeed(dword s)
{
    mrState = s ? s : 0x2545f491UL;
}

static word MrRand(void)
{
    mrState ^= mrState << 13;
    mrState ^= mrState >> 17;
    mrState ^= mrState << 5;
    return (word)(mrState >> 8);
}

/* MrNum flags */
#define MR_POS   1      /* positive only */
#define MR_SHORT 2      /* some mantissas end in zeros (ties of rounding) */

/* a random number: exponent center +/- spread */
static void MrNum(FloatNum *n, word center, word spread, word flags)
{
    word k, i;
    word *w[4];

    n->F_mantissa_wd3 = (word)(MrRand() | 0x8000);
    n->F_mantissa_wd2 = MrRand();
    n->F_mantissa_wd1 = MrRand();
    n->F_mantissa_wd0 = MrRand();
    if ((flags & MR_SHORT) && (MrRand() & 3) == 0) {
        w[0] = &n->F_mantissa_wd0; w[1] = &n->F_mantissa_wd1;
        w[2] = &n->F_mantissa_wd2; w[3] = &n->F_mantissa_wd3;
        k = (word)(MrRand() % 63);          /* clear the k low bits */
        for (i = 0; i < 4 && k > 0; i++) {
            if (k >= 16) {
                *w[i] = 0;
                k -= 16;
            } else {
                *w[i] &= (word)(0xffffU << k);
                k = 0;
            }
        }
    }
    n->F_exponent = (word)(center - spread + MrRand() % (2 * spread + 1));
    if (!(flags & MR_POS) && (MrRand() & 1))
        n->F_exponent |= 0x8000;
}

/* ---- the special numbers ---- */

#define MR_NUM_SPECIAL 16
static const word mrSpecial[MR_NUM_SPECIAL][5] = {
    /* exponent, wd3, wd2, wd1, wd0 */
    {0x0000, 0x0000, 0x0000, 0x0000, 0x0000},   /* 0 */
    {0x3fff, 0x8000, 0x0000, 0x0000, 0x0000},   /* 1 */
    {0xbfff, 0x8000, 0x0000, 0x0000, 0x0000},   /* -1 */
    {0x3ffe, 0x8000, 0x0000, 0x0000, 0x0000},   /* 0.5 */
    {0x4000, 0x8000, 0x0000, 0x0000, 0x0000},   /* 2 */
    {0x4002, 0xa000, 0x0000, 0x0000, 0x0000},   /* 10 */
    {0x4000, 0xc90f, 0xdaa2, 0x2168, 0xc235},   /* pi */
    {0x3fff, 0xffff, 0xffff, 0xffff, 0xffff},   /* 2 - ulp */
    {0x3ffe, 0xffff, 0xffff, 0xffff, 0xffff},   /* 1 - ulp/2 */
    {0x3fbf, 0x8000, 0x0000, 0x0000, 0x0000},   /* 2^-64 */
    {0x4040, 0x8000, 0x0000, 0x0000, 0x0001},   /* 2^65 + 2 */
    {0x7ffe, 0xffff, 0xffff, 0xffff, 0xffff},   /* largest */
    {0x0001, 0x8000, 0x0000, 0x0000, 0x0000},   /* smallest */
    {0x7fff, 0x8000, 0x0000, 0x0000, 0x0000},   /* +inf */
    {0xffff, 0x8000, 0x0000, 0x0000, 0x0000},   /* -inf */
    {0x7fff, 0xc000, 0x0000, 0x0000, 0x0000},   /* error (NaN) */
};

#define MR_LARGEST  11
#define MR_SMALLEST 12

static void MrSpecial(FloatNum *n, word i)
{
    n->F_exponent = mrSpecial[i][0];
    n->F_mantissa_wd3 = mrSpecial[i][1];
    n->F_mantissa_wd2 = mrSpecial[i][2];
    n->F_mantissa_wd1 = mrSpecial[i][3];
    n->F_mantissa_wd0 = mrSpecial[i][4];
}

/* ---- the output ---- */

static char mrLine[400];
static word mrLen;

static void MrStr(const char *s)
{
    while (*s && mrLen < sizeof(mrLine) - 1)
        mrLine[mrLen++] = *s++;
    mrLine[mrLen] = 0;
}

static void MrHex(word v)
{
    static const char dig[] = "0123456789abcdef";
    char b[5];
    b[0] = dig[(v >> 12) & 15];
    b[1] = dig[(v >> 8) & 15];
    b[2] = dig[(v >> 4) & 15];
    b[3] = dig[v & 15];
    b[4] = 0;
    MrStr(b);
}

static void MrDec(word v)
{
    char b[6];
    word i = 5;
    b[5] = 0;
    do {
        b[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    MrStr(b + i);
}

static void MrBegin(const char *name, word idx)
{
    mrLen = 0;
    mrLine[0] = 0;
    MrStr(name);
    MrStr(" ");
    MrDec(idx);
}

static void MrNumOut(const FloatNum *n)
{
    MrStr(" ");
    MrHex(n->F_exponent);
    MrStr(":");
    MrHex(n->F_mantissa_wd3);
    MrHex(n->F_mantissa_wd2);
    MrHex(n->F_mantissa_wd1);
    MrHex(n->F_mantissa_wd0);
}

/* the numbers on the stack, top first, until it is empty */
static void MrEnd(void)
{
    FloatNum n;
    word guard = 0;
    while (FloatDepth() > 0 && guard++ < 8) {
        FloatPopNumber(&n);
        MrNumOut(&n);
    }
    put(mrLine);
}

/* ---- the cases ---- */

/*
 * The operation of a case.  No table of function pointers: a pointer to a
 * routine of a library is a virtual far pointer on 16-bit GEOS and cannot
 * be called directly.
 */
enum {
    MR_ADD,
    MR_SUB,
    MR_MUL,
    MR_DIV,
    MR_DIVINT,
    MR_MOD,
    MR_MIN,
    MR_MAX,
    MR_COMP,
    MR_NEG,
    MR_ABS,
    MR_MUL2,
    MR_DIV2,
    MR_MUL10,
    MR_DIV10,
    MR_INV,
    MR_SQR,
    MR_EQ0,
    MR_LT0,
    MR_INT,
    MR_TRUNC,
    MR_FRAC,
    MR_INTFRAC,
    MR_EPS,
    MR_ROUND0,
    MR_ROUND3,
    MR_ROUND12,
    MR_FACT,
    MR_TODWORD,
    MR_TOUNSIG,
    MR_TOIEEE64,
    MR_TOIEEE32,
    MR_SQRT,
    MR_LN,
    MR_LN1PX,
    MR_LOG,
    MR_LG,
    MR_EXP,
    MR_POW,
    MR_SIN,
    MR_COS,
    MR_TAN,
    MR_ASIN,
    MR_ACOS,
    MR_ATAN,
    MR_ATAN2,
    MR_SINH,
    MR_COSH,
    MR_TANH,
    MR_ASINH,
    MR_ACOSH,
    MR_ATANH
};

typedef struct {
    const char *name;
    word        op;
    byte        args;       /* 1 or 2 */
    word        center;     /* exponent of the random arguments */
    word        spread;
    byte        flags;
} MrCase;

/* the operations that take an argument or give no number */
static void MrComp(void)
{
    sword r = FloatComp();
    MrStr(" =");
    MrHex((word)r);
}
static void MrEq0(void)
{
    word r = FloatEq0();
    MrStr(" =");
    MrHex(r);
}
static void MrLt0(void)
{
    word r = FloatLt0();
    MrStr(" =");
    MrHex(r);
}
static void MrToDword(void)
{
    dword d = (dword)FloatFloatToDword();
    MrStr(" =");
    MrHex((word)(d >> 16));
    MrHex((word)d);
}
static void MrToUnsigned(void)
{
    dword d = MR_FLOAT_TO_UNSIGNED();
    MrStr(" =");
    MrHex((word)(d >> 16));
    MrHex((word)d);
}
static void MrToIEEE64(void)
{
    union { double d; word w[4]; } u;
    u.w[0] = u.w[1] = u.w[2] = u.w[3] = 0x5555;
    FloatGeos80ToIEEE64(&u.d);
    MrStr(" =");
    MrHex(u.w[3]); MrHex(u.w[2]); MrHex(u.w[1]); MrHex(u.w[0]);
}
static void MrToIEEE32(void)
{
    union { float f; word w[2]; } u;
    u.w[0] = u.w[1] = 0x5555;
    FloatGeos80ToIEEE32(&u.f);
    MrStr(" =");
    MrHex(u.w[1]); MrHex(u.w[0]);
}

static void MrDo(word op)
{
    switch (op) {
    case MR_ADD: FloatAdd(); break;
    case MR_SUB: FloatSub(); break;
    case MR_MUL: FloatMultiply(); break;
    case MR_DIV: FloatDivide(); break;
    case MR_DIVINT: FloatDIV(); break;
    case MR_MOD: FloatMod(); break;
    case MR_MIN: FloatMin(); break;
    case MR_MAX: FloatMax(); break;
    case MR_COMP: MrComp(); break;
    case MR_NEG: FloatNegate(); break;
    case MR_ABS: FloatAbs(); break;
    case MR_MUL2: FloatMultiply2(); break;
    case MR_DIV2: FloatDivide2(); break;
    case MR_MUL10: FloatMultiply10(); break;
    case MR_DIV10: FloatDivide10(); break;
    case MR_INV: FloatInverse(); break;
    case MR_SQR: FloatSqr(); break;
    case MR_EQ0: MrEq0(); break;
    case MR_LT0: MrLt0(); break;
    case MR_INT: FloatInt(); break;
    case MR_TRUNC: FloatTrunc(); break;
    case MR_FRAC: FloatFrac(); break;
    case MR_INTFRAC: FloatIntFrac(); break;
    case MR_EPS: FloatEpsilon(); break;
    case MR_ROUND0: FloatRound(0); break;
    case MR_ROUND3: FloatRound(3); break;
    case MR_ROUND12: FloatRound(12); break;
    case MR_FACT: FloatFactorial(); break;
    case MR_TODWORD: MrToDword(); break;
    case MR_TOUNSIG: MrToUnsigned(); break;
    case MR_TOIEEE64: MrToIEEE64(); break;
    case MR_TOIEEE32: MrToIEEE32(); break;
    case MR_SQRT: FloatSqrt(); break;
    case MR_LN: FloatLn(); break;
    case MR_LN1PX: FloatLn1plusX(); break;
    case MR_LOG: FloatLog(); break;
    case MR_LG: FloatLg(); break;
    case MR_EXP: FloatExp(); break;
    case MR_POW: FloatExponential(); break;
    case MR_SIN: FloatSin(); break;
    case MR_COS: FloatCos(); break;
    case MR_TAN: FloatTan(); break;
    case MR_ASIN: FloatArcSin(); break;
    case MR_ACOS: FloatArcCos(); break;
    case MR_ATAN: FloatArcTan(); break;
    case MR_ATAN2: FloatArcTan2(); break;
    case MR_SINH: FloatSinh(); break;
    case MR_COSH: FloatCosh(); break;
    case MR_TANH: FloatTanh(); break;
    case MR_ASINH: FloatArcSinh(); break;
    case MR_ACOSH: FloatArcCosh(); break;
    case MR_ATANH: FloatArcTanh(); break;
    }
}

#define MR_RANDOM 120       /* random arguments per case */

static void MrRun(const MrCase *c)
{
    FloatNum a, b;
    word i, j;

    /* the special numbers, for two arguments against each other */
    for (i = 0; i < MR_NUM_SPECIAL; i++) {
        if (c->args == 1) {
            MrBegin(c->name, i);
            MrSpecial(&a, i);
            FloatPushNumber(&a);
            MrDo(c->op);
            MrEnd();
        } else {
            for (j = 0; j < MR_NUM_SPECIAL; j++) {
                MrBegin(c->name, (word)(i * MR_NUM_SPECIAL + j));
                MrSpecial(&a, i);
                MrSpecial(&b, j);
                FloatPushNumber(&a);
                FloatPushNumber(&b);
                MrDo(c->op);
                MrEnd();
            }
        }
    }
    for (i = 0; i < MR_RANDOM; i++) {
        MrBegin(c->name, (word)(1000 + i));
        MrNum(&a, c->center, c->spread, c->flags);
        FloatPushNumber(&a);
        if (c->args == 2) {
            MrNum(&b, c->center, c->spread, c->flags);
            FloatPushNumber(&b);
        }
        MrDo(c->op);
        MrEnd();
    }
}

static const MrCase mrCases[] = {
    {"add", MR_ADD, 2, 0x3fff, 70, MR_SHORT},
    {"sub", MR_SUB, 2, 0x3fff, 70, MR_SHORT},
    {"mul", MR_MUL, 2, 0x3fff, 3000, MR_SHORT},
    {"div", MR_DIV, 2, 0x3fff, 3000, MR_SHORT},
    {"divint", MR_DIVINT, 2, 0x4010, 20, MR_SHORT},
    {"mod", MR_MOD, 2, 0x4008, 8, MR_SHORT},
    {"min", MR_MIN, 2, 0x3fff, 4, 0},
    {"max", MR_MAX, 2, 0x3fff, 4, 0},
    {"comp", MR_COMP, 2, 0x3fff, 2, 0},
    {"neg", MR_NEG, 1, 0x3fff, 100, 0},
    {"abs", MR_ABS, 1, 0x3fff, 100, 0},
    {"mul2", MR_MUL2, 1, 0x3fff, 100, 0},
    {"div2", MR_DIV2, 1, 0x3fff, 100, 0},
    {"mul10", MR_MUL10, 1, 0x3fff, 100, MR_SHORT},
    {"div10", MR_DIV10, 1, 0x3fff, 100, MR_SHORT},
    {"inv", MR_INV, 1, 0x3fff, 100, MR_SHORT},
    {"sqr", MR_SQR, 1, 0x3fff, 100, MR_SHORT},
    {"eq0", MR_EQ0, 1, 0x3fff, 100, 0},
    {"lt0", MR_LT0, 1, 0x3fff, 100, 0},
    {"int", MR_INT, 1, 0x4000, 66, MR_SHORT},
    {"trunc", MR_TRUNC, 1, 0x4000, 66, MR_SHORT},
    {"frac", MR_FRAC, 1, 0x4000, 66, MR_SHORT},
    {"intfrac", MR_INTFRAC, 1, 0x4000, 66, MR_SHORT},
    {"eps", MR_EPS, 1, 0x3fff, 100, 0},
    {"round0", MR_ROUND0, 1, 0x4000, 20, MR_SHORT},
    {"round3", MR_ROUND3, 1, 0x3ffc, 20, MR_SHORT},
    {"round12", MR_ROUND12, 1, 0x3ffc, 20, MR_SHORT},
    {"fact", MR_FACT, 1, 0x4004, 5, MR_POS},
    {"todword", MR_TODWORD, 1, 0x4010, 18, MR_SHORT},
    {"tounsig", MR_TOUNSIG, 1, 0x4010, 18, MR_SHORT},
    {"toieee64", MR_TOIEEE64, 1, 0x3fff, 1100, 0},
    {"toieee32", MR_TOIEEE32, 1, 0x3fff, 140, 0},
    {"sqrt", MR_SQRT, 1, 0x3fff, 200, MR_POS},
    {"ln", MR_LN, 1, 0x3fff, 200, MR_POS},
    {"ln1px", MR_LN1PX, 1, 0x3ffd, 3, 0},
    {"log", MR_LOG, 1, 0x3fff, 200, MR_POS},
    {"lg", MR_LG, 1, 0x3fff, 200, MR_POS},
    {"exp", MR_EXP, 1, 0x4000, 4, 0},
    {"pow", MR_POW, 2, 0x4000, 3, MR_POS},
    {"sin", MR_SIN, 1, 0x4000, 6, 0},
    {"cos", MR_COS, 1, 0x4000, 6, 0},
    {"tan", MR_TAN, 1, 0x4000, 6, 0},
    {"asin", MR_ASIN, 1, 0x3ffd, 3, 0},
    {"acos", MR_ACOS, 1, 0x3ffd, 3, 0},
    {"atan", MR_ATAN, 1, 0x3fff, 20, 0},
    {"atan2", MR_ATAN2, 2, 0x3fff, 10, 0},
    {"sinh", MR_SINH, 1, 0x3fff, 4, 0},
    {"cosh", MR_COSH, 1, 0x3fff, 4, 0},
    {"tanh", MR_TANH, 1, 0x3fff, 4, 0},
    {"asinh", MR_ASINH, 1, 0x3fff, 10, 0},
    {"acosh", MR_ACOSH, 1, 0x4002, 3, MR_POS},
    {"atanh", MR_ATANH, 1, 0x3ffd, 3, 0},
};

/* FloatAdd at every distance of the exponents, both signs */
static void MrAddShift(void)
{
    FloatNum a, b;
    word k, s;
    for (k = 0; k < 70; k++)
        for (s = 0; s < 8; s++) {
            MrBegin("addk", (word)(k * 8 + s));
            MrNum(&a, 0x3fff, 0, MR_SHORT);
            MrNum(&b, 0x3fff, 0, MR_SHORT);
            a.F_exponent = (word)((s & 1) ? 0xbfff : 0x3fff);
            b.F_exponent = (word)(((s & 2) ? 0xbfff : 0x3fff) - k);
            if (s & 4) {
                FloatPushNumber(&b);
                FloatPushNumber(&a);
            } else {
                FloatPushNumber(&a);
                FloatPushNumber(&b);
            }
            FloatAdd();
            MrEnd();
        }
}

/* integers to numbers and back */
static void MrIntegers(void)
{
    word i;
    dword d;
    for (i = 0; i < 200; i++) {
        d = ((dword)MrRand() << 16) | MrRand();
        if (i < 40)
            d >>= (i % 32);
        MrBegin("dword", i);
        FloatDwordToFloat((sdword)d);
        MrEnd();
        MrBegin("unsig", i);
        MR_UNSIGNED_TO_FLOAT(d);
        MrEnd();
        MrBegin("word", i);
        FloatWordToFloat((word)d);
        MrEnd();
    }
}

/* IEEE numbers to GEOS-80 */
static void MrFromIEEE(void)
{
    union { double d; word w[4]; } u;
    union { float f; word w[2]; } v;
    word i;
    for (i = 0; i < 200; i++) {
        u.w[3] = MrRand();
        u.w[2] = MrRand();
        u.w[1] = MrRand();
        u.w[0] = MrRand();
        if (i < 8)                          /* +/-0, denormals */
            u.w[3] &= (word)((i & 1) ? 0x800f : 0x000f);
        if (i < 4)
            u.w[2] = u.w[1] = u.w[0] = 0;
        if ((u.w[3] & 0x7ff0) == 0x7ff0)    /* no infinity or NaN */
            u.w[3] ^= 0x4000;
        MrBegin("fromieee64", i);
        FloatIEEE64ToGeos80(&u.d);
        MrEnd();
        v.w[1] = MrRand();
        v.w[0] = MrRand();
        if (i < 8)
            v.w[1] &= (word)((i & 1) ? 0x807f : 0x007f);
        if (i < 4)
            v.w[0] = 0;
        if ((v.w[1] & 0x7f80) == 0x7f80)
            v.w[1] ^= 0x4000;
        MrBegin("fromieee32", i);
        FloatIEEE32ToGeos80(&v.f);
        MrEnd();
    }
}

/* powers of ten through FloatRound's and FFA's use; random numbers */
static void MrRandom(void)
{
    word i, j;
    static const dword seeds[4] = {0UL, 1UL, 0x12345678UL, 0xfffffff0UL};
    FloatNum n;
    for (i = 0; i < 4; i++) {
        FloatRandomize(RGIF_USE_SEED, seeds[i]);
        for (j = 0; j < 16; j++) {
            MrBegin("random", (word)(i * 16 + j));
            FloatRandom();
            MrEnd();
        }
        for (j = 0; j < 8; j++) {
            MrBegin("randomn", (word)(i * 16 + j));
            MrNum(&n, 0x4005, 5, MR_POS);
            FloatPushNumber(&n);
            FloatRandomN();
            MrEnd();
        }
    }
}

/* FloatFloatToAscii and back with FloatAsciiToFloat */
static void MrAscii(void)
{
    static const word fmt[6][3] = {
        /* flags, digits, decimals */
        {0, 15, 15},
        {FFAF_USE_COMMAS, 12, 2},
        {FFAF_SCIENTIFIC, 15, 10},
        {FFAF_NO_TRAIL_ZEROS, 15, 15},
        {FFAF_PERCENT, 10, 3},
        {FFAF_DONT_USE_SCIENTIFIC, 15, 5},
    };
    char buf[FLOAT_TO_ASCII_HUGE_BUF_LEN];
    FloatNum n, r;
    word i, f, len;
    for (i = 0; i < 150; i++) {
        if (i == MR_LARGEST || i == MR_SMALLEST)
            continue;   /* 10^4932 overflows: the original loops forever */
        if (i < MR_NUM_SPECIAL)
            MrSpecial(&n, i);
        else
            MrNum(&n, 0x3fff, i < 100 ? 60 : 3000, MR_SHORT);
        for (f = 0; f < 6; f++) {
            MrBegin("ffa", (word)(i * 8 + f));
            FloatPushNumber(&n);
            len = FloatFloatToAscii_StdFormat(buf, NULL, fmt[f][0],
                                              fmt[f][1], fmt[f][2]);
            MrStr(" ");
            MrDec(len);
            MrStr(" \"");
            MrStr(buf);
            MrStr("\"");
            MrEnd();
            if (f == 2 || f == 3) {
                MrBegin("atof", (word)(i * 8 + f));
                for (len = 0; buf[len]; len++)
                    ;
                r.F_exponent = 0x1234;
                MrStr(FloatAsciiToFloat(FAF_STORE_NUMBER, len, buf, &r)
                      ? " err" : " ok");
                MrNumOut(&r);
                MrEnd();
            }
        }
    }
}

static void MrRunAll(void)
{
    word i;
    MrSeed(1);
    for (i = 0; i < sizeof(mrCases) / sizeof(mrCases[0]); i++)
        MrRun(&mrCases[i]);
    MrAddShift();
    MrIntegers();
    MrFromIEEE();
    MrRandom();
    MrAscii();
}
