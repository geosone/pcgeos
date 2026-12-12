/*
 * apmCustom.c -- the machine specific part of the APM power drivers
 * (apmCustom.asm), empty for a PC.
 *
 * APMCheckForOnOffPress: FALSE for a press of the on/off button.  The asm
 * has no code for a PC (HAS_COMPLEX_ON_OFF_BUTTON false: "fill this
 * out") and returned the carry it was called with, which is clear: every
 * suspend request of the BIOS counts as a press.  So it does here.
 *
 * APMReadRTC: empty in the asm; the clock after a suspend is the host's
 * (apmIdle.goc).
 */
#include "apm.h"

Boolean APMCheckForOnOffPress(void)
{
    return FALSE;
}

void APMReadRTC(void)
{
}
