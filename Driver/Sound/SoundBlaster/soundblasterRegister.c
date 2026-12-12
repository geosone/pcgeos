/*
 * soundblasterRegister.c -- a register of the FM chip written (the C
 * port of soundblasterRegister.asm).  The driver keeps the values it
 * wrote (ourFMRegisterMap) and may skip a write that changes nothing.
 */
#include "soundblaster.h"

/* SBDWriteFMReg: reg, value, FMRWM_ALWAYS or FMRWM_ONLY_ON_CHANGE; a
 * register the chip does not have is not written */
void SBDWriteFMReg(byte reg, byte value, byte mode)
{
    if (!SBDValidFMRegister(reg))
	return;
    if (mode != FMRWM_ALWAYS && ourFMRegisterMap[reg] == value)
	return;
    ourFMRegisterMap[reg] = value;
    ghal_io_out8((word) (basePortAddress + SB_FM_STATUS), reg);
    MicroDelay(TICKS_TO_DELAY_AFTER_SELECT);
    ghal_io_out8((word) (basePortAddress + SB_FM_DATA), value);
    MicroDelay(TICKS_TO_DELAY_AFTER_WRITE);
}
