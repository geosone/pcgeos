/*
 * floatConvert.c -- after floatConvert.asm: FloatAsciiToFloat, a string
 * to a number.
 *
 * Format: optional spaces, an optional sign, digits (the thousands
 * separator may stand between them), optionally the decimal separator and
 * digits, optionally E or e, a sign and the digits of the exponent.  The
 * string ends at a null or after stringLength characters.  SBCS.
 */
#include "fpstack.h"

/* FAF_stackFrame */
typedef struct {
    byte        resultFlag;
    const char *source;
    byte        numChars;
    byte        numCharsRead;
    byte        consumed;       /* the last NextChar took a character */
    byte        negNum;
    byte        negExp;
    char        thousandsSep;
    char        decimalSep;
    byte        errorFlag;
} FAF_stackFrame;

/* NextChar: the next character, or 0 at the end ("carry") */
static int NextChar(FAF_stackFrame *f, char *c)
{
    if (f->numChars <= f->numCharsRead) {
        f->consumed = 0;
        *c = 0;
        return 0;
    }
    f->consumed = 1;
    f->numCharsRead++;
    *c = *f->source++;
    return *c != 0;
}

/* UngetChar: give back the last character (Port32: only if NextChar took
 * one; the asm stepped back before the string when it had none) */
static void UngetChar(FAF_stackFrame *f)
{
    if (!f->consumed)
        return;
    f->consumed = 0;
    f->source--;
    f->numCharsRead--;
}

static int NextNonSpaceChar(FAF_stackFrame *f, char *c)
{
    for (;;) {
        if (!NextChar(f, c))
            return 0;
        if (*c != '\n' && *c != '\r' && *c != '\t' && *c != ' ')
            return 1;
    }
}

/* NextDigit: 1 and its value in *d, else 0 with the character in *c */
static int NextDigit(FAF_stackFrame *f, char *c, int *d)
{
    if (!NextNonSpaceChar(f, c))
        return 0;
    if (*c < '0' || *c > '9')
        return 0;
    *d = *c - '0';
    return 1;
}

/* FloatAsciiToInteger: push the digits as a number; returns the
 * character after them */
static char FloatAsciiToInteger(FAF_stackFrame *f)
{
    char c;
    int d;
    Float0();
    for (;;) {
        if (NextDigit(f, &c, &d)) {
            FloatMultiply10();
            FloatWordToFloat((word)d);
            FloatAdd();
            continue;
        }
        if (c != f->thousandsSep || c == 0)
            return c;
    }
}

/* FloatAsciiToFraction: push 0.digits; returns the character after
 * them.  The asm kept the digits on the processor stack and added them
 * from the last one; so does this (in an array). */
static char FloatAsciiToFraction(FAF_stackFrame *f)
{
    byte digits[256];
    int n = 0, d;
    char c;
    Float0();
    while (NextDigit(f, &c, &d)) {
        if (n < (int)sizeof digits)
            digits[n++] = (byte)d;
    }
    if (n == 0)
        return c;
    while (n > 0) {
        Float10();
        FloatDivide();
        FloatWordToFloat(digits[--n]);
        FloatAdd();
    }
    Float10();
    FloatDivide();
    return c;
}

Boolean _pascal FloatAsciiToFloat(word floatAtoFflags, word stringLength,
                                  void *string, void *resultLocation)
{
    FAF_stackFrame f;
    char c;
    dword d;
    sdword e;

    f.resultFlag = (byte)floatAtoFflags;
    f.numChars = (byte)stringLength;    /* the asm took cl */
    f.source = (const char *)string;
    f.numCharsRead = 0;
    f.consumed = 0;
    f.negNum = f.negExp = f.errorFlag = 0;
    f.decimalSep = (char)FloatGetDecimalSeperator();
    f.thousandsSep = (char)FloatGetThousandsSeperator();

    (void)NextNonSpaceChar(&f, &c);
    if (c == '-')
        f.negNum = 1;
    else if (c != '+')
        UngetChar(&f);

    c = FloatAsciiToInteger(&f);
    if (c == f.decimalSep && c != 0) {
        c = FloatAsciiToFraction(&f);
        FloatAdd();
    }
    if (c == 'E' || c == 'e') {
        int digit;
        if (NextDigit(&f, &c, &digit)) {
            UngetChar(&f);
        } else if (c == '-') {
            f.negExp = 1;
        } else if (c != '+') {
            f.errorFlag = 1;
            goto doneConvert;
        }
        if (FloatAsciiToInteger(&f) != 0)
            f.errorFlag = 1;
        (void)FpFloatToDword(&d);
        e = (sdword)d;
        if (e > DECIMAL_EXPONENT_UPPER_LIMIT) {
            e = DECIMAL_EXPONENT_UPPER_LIMIT;
            f.errorFlag = 1;
        } else if (e < DECIMAL_EXPONENT_LOWER_LIMIT) {
            e = DECIMAL_EXPONENT_LOWER_LIMIT;
            f.errorFlag = 1;
        }
        Float10ToTheX((sword)e);
        if (f.negExp)
            FloatDivide();
        else
            FloatMultiply();
    } else if (c != 0) {
        f.errorFlag = 1;
    }

doneConvert:
    if (f.negNum)
        FloatNegate();
    if (!(f.resultFlag & FAF_PUSH_RESULT) && (f.resultFlag & FAF_STORE_NUMBER))
        (void)FloatPopNumber((FloatNum *)resultLocation);
    return f.errorFlag != 0;
}
