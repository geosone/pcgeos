/*
 * bsnwav.c -- NewWave play (the C port of bsnwav.asm): the caller fills
 * the halves of the secondary buffer (BSDNWAllocSecBuf) itself while the
 * DSP plays them in auto-initialized DMA (BSDNWStartPlay), told by an
 * interrupt for each half (BSNWISR), which silences the half played
 * if the caller says (bsOptions bit 0, the default) it does not keep its
 * own.  The registers of the functions, as in the asm:
 *
 *   BSDNWGetStatus	out DR_cx: dacStatus (high byte), bsStatus (low)
 *   BSDNWGetAIState	DR_cx: high byte not 0: bsOptions = the low byte;
 *			out DR_cx: the half being played (high byte) and the
 *			count of halves done (low byte; not reset: the
 *			caller keeps count)
 *   BSDNWStartPlay	the sampling set by BSDRecSetSampling, the buffer
 *			by BSDNWAllocSecBuf; out DR_cx 0, or 1 if the DAC is
 *			busy
 *   BSDNWSetPause	DR_cx low byte 0 asks, 1 pauses, 2 continues; out
 *			DR_cx high byte the state (0 if not playing)
 *
 * The Sound Blaster Pro plays 8 bits, in stereo only in its high speed
 * mode (the mixer's output register has its stereo bit set and the
 * filter off, BSResetMode puts them back; the DSP leaves the mode by a
 * reset only, bswav.c, BSSecondUnlock).
 *
 * The DAC's stream and NewWave play do not play at once: the DAC wins
 * (dacStatus).
 */
#include "bsd8st.h"
#include <string.h>

byte bsOptions = 1;
byte bsPause;

/* BSDNWSetPause */
void BSDNWSetPause(DriverRegs *r)
{
    byte cl = (byte) r->DR_cx, ch = 0;

    if (!dacStatus && bsStatus == BSNW_PLAY_RUN) {
	ch = bsPause;
	if (cl != ch) {
	    if (ch != 1 && cl == 1) {
		SBDWriteDSP(DSP_DMA_HALT, 0);
		ch = 1;
		bsPause = ch;
	    } else if (cl == 2) {
		SBDWriteDSP(DSP_DMA_CONTINUE, 0);
		ch = 2;
		bsPause = ch;
	    }
	}
    }
    r->DR_cx = (word) (ch << 8 | cl);
}

/* BSDNWGetStatus */
void BSDNWGetStatus(DriverRegs *r)
{
    r->DR_cx = (word) (dacStatus << 8 | bsStatus);
}

/* the mixer's register reg (through the board's ports) */
static byte MixerRead(byte reg)
{
    ghal_io_out8((word) (basePortAddress + SB_MIXER_ADDRESS), reg);
    return ghal_io_in8((word) (basePortAddress + SB_MIXER_DATA));
}

static void MixerWrite(byte reg, byte value)
{
    ghal_io_out8((word) (basePortAddress + SB_MIXER_ADDRESS), reg);
    ghal_io_out8((word) (basePortAddress + SB_MIXER_DATA), value);
}

/* BSDNWStartPlay: the DSP told the rate, the mode (stereo: the mixer's
 * output in stereo, its filter off, the high speed command) and the
 * block (a half of the buffer); it plays on */
void BSDNWStartPlay(DriverRegs *r)
{
    byte cmd = DSP_DMA_PCM_AI_MONO_LOW;

    if (dacStatus) {
	bsStatus = BS_STATE_IDLE;
	r->DR_cx = 1;
	return;
    }
    bsStatus = BSNW_PLAY_PREPARE;
    bsRecDataFlag = 0;
    if (bsChannels == 2) {
	MixerWrite(MIXER_OUTPUT, (byte) (MixerRead(MIXER_OUTPUT) | 0x02));
	cmd = DSP_DMA_PCM_AI_HIGH;
    }
    DSPFormatCommand = cmd;
    BSDRecSetTimeConst();
    if (bsChannels == 2) {
	filterState = MixerRead(MIXER_OUTPUT);
	MixerWrite(MIXER_OUTPUT, (byte) (filterState | 0x20));
	hsFlag = 1;
    }
    BSDRecSetTransferSize();
    bsStatus = BSNW_PLAY_RUN;
    bsRecDataHalf = 0;
    bsRecDataFlag = 0;
    SBDWriteDSP(DSPFormatCommand, 0);
    r->DR_cx = 0;
}

/* BSDNWGetAIState */
void BSDNWGetAIState(DriverRegs *r)
{
    if ((byte) (r->DR_cx >> 8))
	bsOptions = (byte) r->DR_cx;
    r->DR_cx = (word) (bsRecDataHalf << 8 | bsRecDataFlag);
}

/* BSNWISR: a half played: silence in it (the caller's data was played
 * or not there) unless the caller keeps its own, then it counts and the
 * next half is the other */
void BSNWISR(void)
{
    word cx = bufferO2;

    if (cx && secBuf.ptr && (bsOptions & 1)) {
	byte *p = secBuf.ptr;

	if (bsRecDataHalf)
	    p += cx;
	memset(p, 0x80, cx);
    }
    bsRecDataFlag++;
    bsRecDataHalf ^= 1;
}

/*
 * BSResetMode: the stereo mode of recording or NewWave play off again:
 * the mixer's filter register as it was and the DSP in mono mode
 * (recording), the output register as it was (NewWave play).
 */
void BSResetMode(void)
{
    if (bsStatus == BSREC_STATE_RUN) {
	MixerWrite(MIXER_FILTER, filterState);
	SBDWriteDSP(DSP_MONO_MODE, 0);
    } else {
	MixerWrite(MIXER_OUTPUT, filterState);
	MixerWrite(MIXER_OUTPUT,
		   (byte) (MixerRead(MIXER_OUTPUT) & ~0x02));
    }
}
