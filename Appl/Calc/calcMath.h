/***********************************************************************
 * calcMath.h -- the arithmetic of the Calculator (calcMath.asm) in C:
 * 32.32 fixed point numbers (DDFixed, a signed 64 bit number of which
 * the low 32 bits are the fraction), with the quirks of the assembly
 * code kept.  The carry flag that the assembly routines returned is a
 * Boolean result here: TRUE for "carry set".
 *
 * Plain C (no goc), so that a host test can use the file as it is.
 ***********************************************************************/
#ifndef __CALCMATH_H
#define __CALCMATH_H

#include <geos.h>

/* a + b into *a; TRUE: the signed sum overflowed */
extern Boolean CalcAdd(DDFixed *a, const DDFixed *b);
/* a - b into *a; TRUE: the signed difference overflowed */
extern Boolean CalcSubtract(DDFixed *a, const DDFixed *b);
/* a * b into *a (rounded to the nearest, half up); TRUE: overflow */
extern Boolean CalcMultiply(DDFixed *a, const DDFixed *b);
/* a / b into *a; TRUE: b is zero */
extern Boolean CalcDivide(DDFixed *a, const DDFixed *b);
/* a / b into *a for the unsigned values; TRUE: b is zero */
extern Boolean CalcUDivide(DDFixed *a, const DDFixed *b);
/* the number of a text (digits, the decimal character, a leading '-')
 * into *result; TRUE: overflow */
extern Boolean CalcAToF(char decimalChar, const char *text,
			DDFixed *result);
/* the text of a number (at most MAX_NUM_LENGTH characters with the
 * null) with at most `precision' decimals, rounded half up */
extern void CalcFToA(char decimalChar, word precision,
		     const DDFixed *value, char *buffer);

#endif
