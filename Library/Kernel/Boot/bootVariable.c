/*
 * bootVariable.c -- after bootVariable.def: the variables of the module that
 * the port has, under their asm names.
 */
#include "kernelC.h"
#include <system.h>

ExitFlags exitFlags;	/* EndGeos reads EF_RESET */

/* pen mode, [system] (BootLoadPenDefaults) */
Boolean penBoolean;			/* penBased */
word penTimeout = 54;			/* inkTimeout, ticks */
word inkDefaultWidthAndHeight = 0x0202;	/* penWidth, the brush */
byte autoCenterBoolean;			/* autoCursorCentering */
