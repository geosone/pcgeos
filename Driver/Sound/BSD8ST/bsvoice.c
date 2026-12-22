/*
 * bsvoice.c -- the 9 FM voices of the board (the C port of bsvoice.asm):
 * a note on and off, a voice silenced, a voice given an instrument.  The
 * instruments (InstrumentTable, the SBIEnvelopeFormat patches of the
 * asm) are bsInstruments, made from this directory's bsvoice.asm by
 * sbigen.
 *
 * The asm's SBDVoiceOn had its two exits the wrong way round (a voice
 * above 8 or a frequency of 20 Hz or less jumped to cleanUpStack, which
 * pops what was not pushed yet; one of 6243 Hz or more to done, which
 * leaves it pushed): those notes are not played, as in the Sound Blaster
 * driver of the SDK.
 *
 * Port32: an instrument table of the caller's own (table not
 * IT_STANDARD_TABLE: a far pointer in the asm) cannot be passed in the
 * registers; the patch is taken from the standard table (bsd8st.h).
 */
#include "bsd8st.h"

/* the modulator's operator cell of each voice (the carrier's is
 * DISP_FROM_MOD_TO_CAR after it) */
static const byte modOpCellTable[NUM_OF_VOICES] = {
    0x00, 0x01, 0x02, 0x08, 0x09, 0x0a, 0x10, 0x11, 0x12
};

/*
 * SBDVoiceOn: a note of freq Hz at volume (0-ffffh) on a voice (0-8).
 *
 *	frequency = 50000 * F-NUMBER * 2**(BLOCK-20)
 *
 * so F-NUMBER * 2**(BLOCK-1) = frequency * 2**16 / 6250 (the chip goes
 * up to 6243 Hz); BLOCK is the highest bit of that above bit 8.
 */
void SBDVoiceOn(word freq, word volume, word voice)
{
    word car, fnum, mask = 0x8000, block = 7;
    byte ksl, level;

    if (voice > 8)
	return;
    if (freq <= 20 || freq >= 6243)	/* the ear, the board */
	return;
    car = (word) (modOpCellTable[voice] + DISP_FROM_MOD_TO_CAR);
    fnum = (word) (((dword) freq << 16) / 6250);
    while (!(fnum & mask)) {
	mask >>= 1;
	if (--block == 0)
	    break;
    }
    /* (block 0: the asm shifted by 255, which leaves nothing) */
    fnum = block ? (word) (fnum >> (block - 1)) : 0;
    fnum = (word) (fnum + (block << 10));	/* the block over F high */
    /* the carrier's total level is the volume: an attenuation of 6
     * bits, the key scaling kept */
    ksl = (byte) (ourFMRegisterMap[FMRM_TOTAL_LEVEL + car] & OR_KSL);
    level = (byte) (((byte) (255 - (volume >> 8)) >> 2) + ksl);
    SBDWriteFMReg((byte) (FMRM_TOTAL_LEVEL + car), level,
		  FMRWM_ONLY_ON_CHANGE);
    SBDWriteFMReg((byte) (FMRM_FREQ + voice), (byte) fnum,
		  FMRWM_ONLY_ON_CHANGE);
    SBDWriteFMReg((byte) (FMRM_FREQ + voice + DISP_FROM_FREQ_TO_BLOCK),
		  (byte) ((fnum >> 8) | FNHR_KEY_ON), FMRWM_ONLY_ON_CHANGE);
}

/*
 * SBDChangeEnvelope: a voice (0-8) given an instrument: table 0
 * (IT_STANDARD_TABLE) and the patch; TRUE (carry) for a bad voice
 */
Boolean SBDChangeEnvelope(word table, word patch, word voice)
{
    const byte *e;
    byte reg;

    (void) table;			/* (soundblaster.h) */
    if (voice > 8)
	return TRUE;			/* changeError */
    EC_ERROR_IF(patch >= bsInstrumentCount, BAD_VOICE_PATCH);
    if (patch >= bsInstrumentCount)
	return TRUE;
    e = bsInstruments[patch];
    SBDWriteFMReg((byte) (FMRM_FEEDBACK + voice), e[SBIEF_FEEDBACK],
		  FMRWM_ONLY_ON_CHANGE);
    /* the modulator's cell */
    reg = (byte) (FMRM_TIMBRE + modOpCellTable[voice]);
    SBDWriteFMReg(reg, e[SBIEF_MOD_TIMBRE], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_TIMBRE_TO_LEVEL);
    SBDWriteFMReg(reg, e[SBIEF_MOD_SCALING], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_LEVEL_TO_ATTACK);
    SBDWriteFMReg(reg, e[SBIEF_MOD_ATTACK], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_ATTACK_TO_SUSTAIN);
    SBDWriteFMReg(reg, e[SBIEF_MOD_SUSTAIN], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_SUSTAIN_TO_WAVE);
    SBDWriteFMReg(reg, e[SBIEF_MOD_WAVE], FMRWM_ONLY_ON_CHANGE);
    /* the carrier's */
    reg = (byte) (reg - DISP_FROM_MOD_WAVE_TO_CAR_TIMBRE);
    SBDWriteFMReg(reg, e[SBIEF_CAR_TIMBRE], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_TIMBRE_TO_LEVEL);
    SBDWriteFMReg(reg, e[SBIEF_CAR_SCALING], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_LEVEL_TO_ATTACK);
    SBDWriteFMReg(reg, e[SBIEF_CAR_ATTACK], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_ATTACK_TO_SUSTAIN);
    SBDWriteFMReg(reg, e[SBIEF_CAR_SUSTAIN], FMRWM_ONLY_ON_CHANGE);
    reg = (byte) (reg + DISP_FROM_SUSTAIN_TO_WAVE);
    SBDWriteFMReg(reg, e[SBIEF_CAR_WAVE], FMRWM_ONLY_ON_CHANGE);
    return FALSE;
}

/* SBDVoiceOff: the voice's key off (its envelope releases) */
void SBDVoiceOff(word voice)
{
    byte reg;

    if (voice > NUM_OF_VOICES - 1)
	return;
    reg = (byte) (FMRM_BLOCK + voice);
    SBDWriteFMReg(reg, (byte) (ourFMRegisterMap[reg] & ~FNHR_KEY_ON),
		  FMRWM_ALWAYS);
}

/* SBDVoiceSilence: the key off and the carrier's attenuation at its
 * maximum: silent at once */
void SBDVoiceSilence(word voice)
{
    if (voice > NUM_OF_VOICES - 1)
	return;
    SBDVoiceOff(voice);
    SBDWriteFMReg((byte) (DISP_FROM_MOD_TO_CAR + FMRM_TOTAL_LEVEL +
			  modOpCellTable[voice]), 0xff, FMRWM_ALWAYS);
}
