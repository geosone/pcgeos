/*
 * floatC.c -- after floatC.asm: the C stubs of the library.  On Port32
 * the routines have the C interface of math.h themselves; what is left
 * here is FloatFloatIEEE64ToAscii_StdFormat, which converts its argument
 * first.
 */
#include <string.h>
#include "fpstack.h"

/* FLOATFLOATIEEE64TOASCII_STDFORMAT: the number is an IEEE 64-bit one.
 * The asm popped it into a local and passed its address (ds:si), but
 * without FFAF_FROM_ADDR the conversion took it from the (now empty)
 * stack, unless the caller passed that flag.  Port32 sets it. */
word _pascal FloatFloatIEEE64ToAscii_StdFormat(char *string,
                                               IEEE64FloatNum number,
                                               FloatFloatToAsciiFormatFlags format,
                                               word numDigits,
                                               word numFractionalDigits)
{
    double d;                           /* only its bits */
    FloatNum n;
    memcpy(&d, &number, sizeof d);
    FpIEEE64ToGeos80(&d);
    (void)FloatPopNumber(&n);
    return FloatFloatToAscii_StdFormat(string, &n, format | FFAF_FROM_ADDR,
                                       numDigits,
                                       numFractionalDigits);
}
