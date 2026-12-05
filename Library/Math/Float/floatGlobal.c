/*
 * floatGlobal.c -- after floatGlobal.asm: the global routines that lock
 * the stack around a near routine (FLOATADD, FloatEq0Far, ...).
 *
 * The stack is dereferenced on every access (floatStack.c), so most of
 * them are the routine itself with the C interface of math.h; the asm's
 * dispatcher (FloatDispatch) only added the error status of the result,
 * which no C caller sees.  What is left here are the routines whose C
 * interface differs from the near routine.
 */
#include <string.h>
#include "fpstack.h"
#include "floatConstant.h"

/* FLOATFLOATTODWORD: pops X; out of range gives 0x80000000 with
 * FLOAT_GEN_ERR in the low byte, as the asm left it in al */
sdword _pascal FloatFloatToDword(void)
{
    dword d;
    if (FpFloatToDword(&d))
        d = (d & 0xffffff00u) | FLOAT_GEN_ERR;
    return (sdword)d;
}

dword _pascal FloatFloatToUnsigned(void)
{
    dword d;
    if (FpFloatToUnsigned(&d))
        d = (d & 0xffffff00u) | FLOAT_GEN_ERR;
    return d;
}

/* FloatGeos80ToIEEE64Far, FloatIEEE64ToGeos80Far, and the 32-bit ones */
void _pascal FloatGeos80ToIEEE64(double *num)
{
    FpGeos80ToIEEE64(num);
}

void _pascal FloatIEEE64ToGeos80(double *num)
{
    FpIEEE64ToGeos80(num);
}

void _pascal FloatGeos80ToIEEE32(float *num)
{
    dword d = FpGeos80ToIEEE32();
    memcpy(num, &d, sizeof d);
}

void _pascal FloatIEEE32ToGeos80(float *num)
{
    dword d;
    memcpy(&d, num, sizeof d);
    FpIEEE32ToGeos80(d);
}
