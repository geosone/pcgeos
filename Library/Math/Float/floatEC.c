/*
 * floatEC.c -- after floatEC.asm: the error checks of the float stack.
 * The asm checked the stack segment and its pointers; the Port32 stack
 * (floatStack.c) checks its depth on every access, so what is left are
 * the checks of the arguments.
 */
#include "fpstack.h"
#include "floatConstant.h"
#include <ec.h>

/* FloatCheckNArgs: at least n numbers on the stack */
void FloatCheckNArgs(int n)
{
    EC_ERROR_IF(FpDepth() < n, FLOAT_INSUFFICIENT_ARGUMENTS_ON_STACK);
    (void)n;
}

/* FloatCheckLegalDecimalExponent */
void FloatCheckLegalDecimalExponent(int exponent)
{
    EC_ERROR_IF(exponent < DECIMAL_EXPONENT_LOWER_LIMIT ||
                exponent > DECIMAL_EXPONENT_UPPER_LIMIT,
                FLOAT_BAD_DECIMAL_EXPONENT);
    (void)exponent;
}
