/*
 * nopower.h -- the string indices of the empty power driver
 * (nopowerStrings.goc, the chunks of nopowerStrings.asm in order).
 */
#ifndef NOPOWER_H
#define NOPOWER_H

#include "powerCommon.h"

#define NUMBER_OF_CUSTOM_POWER_WARNINGS	1
#define PW_NO_POWER_SAMPLE_CUSTOM_WARNING PW_CUSTOM_1

enum {
    /* the six of the batteries and the custom one: the asm's
     * NUMBER_OF_STANDARD_POWER_WARNINGS (7) counts PW_CUSTOM_1 too, so
     * ConveyWarning's eighth bit (PW_CUSTOM_2, never set) would show
     * OpenCOM1String, as in the asm */
    NPS_MAIN_WARNING = 0,
    NPS_OPEN_COM1 = 7,
    NPS_OPEN_PCOM1 = NPS_OPEN_COM1 + 4,
    NPS_OPEN_LPT1 = NPS_OPEN_PCOM1 + 4,
    NPS_NUM_LPT = 3,		/* no LPT4 string in the asm */
    NPS_COUNT = NPS_OPEN_LPT1 + NPS_NUM_LPT
};

#endif /* NOPOWER_H */
