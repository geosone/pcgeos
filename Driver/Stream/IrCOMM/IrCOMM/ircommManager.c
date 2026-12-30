/*
 * ircommManager.c -- ircommManager.asm only includes the other files of
 * IrCOMM/ (ircommGeode.def, ircommConstant.def, ircommMain.asm,
 * ircommUtils.asm, ircommCallback.asm): in the C build that is the
 * CMake list of the driver and ircommInt.h.  The one thing the file had
 * is the order of the segments, which the C build has no use for.
 */
#include "../ircommInt.h"
