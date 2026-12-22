/*
 * bsnwav.c -- NewWave play (the C port of bsnwav.asm): the caller fills
 * the halves of the secondary buffer (BSDNWAllocSecBuf) itself while the
 * DSP plays them in auto-initialized DMA (BSDNWStartPlay), told by an
 * interrupt for each half (BSNWISR), which silences the half played
 * unless the caller says (bsOptions) it keeps its own.  The registers
 * of the functions, as in the asm:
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
 * The DAC's stream and NewWave play do not play at once: the DAC wins
 * (dacStatus).
 */
#include "bsd16.h"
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

/* BSDNWStartPlay: the DSP told the rate, the sample format and the
 * block (a half of the buffer); it plays on */
void BSDNWStartPlay(DriverRegs *r)
{
    byte mode;
    word cx;

    if (dacStatus) {
	bsStatus = BS_STATE_IDLE;
	r->DR_cx = 1;
	return;
    }
    bsStatus = BSNW_PLAY_PREPARE;
    bsRecDataFlag = 0;
    SBDWriteDSP(DSP_SET_SAMPLE_RATE, 0);
    SBDWriteDSP((byte) (bsRecSamplerate >> 8), 0);
    SBDWriteDSP((byte) bsRecSamplerate, 0);
    bsStatus = BSNW_PLAY_RUN;
    bsRecDataHalf = 0;
    bsRecDataFlag = 0;
    if (bsRecBits == 16) {
	SBDWriteDSP(DSP_16BIT_OUTPUT, 0);
	mode = bsRecChannels == 1 ? DSP_MODE_16BIT_MONO :
	    DSP_MODE_16BIT_STEREO;
    } else {
	SBDWriteDSP(DSP_8BIT_OUTPUT, 0);
	mode = bsRecChannels == 1 ? DSP_MODE_8BIT_MONO :
	    DSP_MODE_8BIT_STEREO;
    }
    SBDWriteDSP(mode, 0);
    cx = bufferO2;
    if (bsRecBits == 16)
	cx >>= 1;			/* words */
    cx--;
    SBDWriteDSP((byte) cx, 0);
    SBDWriteDSP((byte) (cx >> 8), 0);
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
 * or not there), then it counts and the next half is the other */
void BSNWISR(void)
{
    word cx = bufferO2;

    if (cx && secBuf.ptr && (bsOptions | 1)) {
	byte *p = secBuf.ptr;
	byte fill = bsRecBits == 16 ? 0 : 0x80;

	if (bsRecDataHalf)
	    p += cx;
	memset(p, fill, cx);
    }
    bsRecDataFlag++;
    bsRecDataHalf ^= 1;
}
