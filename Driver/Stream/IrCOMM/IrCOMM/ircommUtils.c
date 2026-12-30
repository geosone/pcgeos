/*
 * ircommUtils.c -- ircommUtils.asm has the two routines that find the
 * driver's dgroup (IrCommGetDGroupDS and IrCommGetDGroupES); in C the
 * driver's data are plain globals (ircommInt.h) and there is nothing to
 * port.
 */
#include "../ircommInt.h"
