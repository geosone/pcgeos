/*
 * floatComp.c -- after floatComp.asm: Comparison routines for the
 * floating point library (FloatMin, FloatMax, FloatLt0, FloatEq0,
 * FloatGt0).  The C interface returns what the asm put in the carry.
 */
#include "fpstack.h"

/* FloatMin: ( X1 X2 -- min ) */
void _pascal FloatMin(void)
{
    if (FloatComp() > 0)
        FloatSwap();
    FloatDrop();
}

/* FloatMax: ( X1 X2 -- max ) */
void _pascal FloatMax(void)
{
    if (FloatComp() < 0)
        FloatSwap();
    FloatDrop();
}

/* FloatLt0, FloatEq0, FloatGt0: pop X; 1 if X < 0, = 0, > 0 */
word _pascal FloatLt0(void)
{
    int s = FloatSign();
    FloatDrop();
    return s < 0;
}

word _pascal FloatEq0(void)
{
    int s = FloatSign();
    FloatDrop();
    return s == 0;
}

word _pascal FloatGt0(void)
{
    int s = FloatSign();
    FloatDrop();
    return s > 0;
}
