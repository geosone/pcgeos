/*
 * bsrecord.c -- recording (the C port of bsrecord.asm): the board's ADC
 * in auto-initialized DMA over a buffer of the caller's size (the 8237
 * writes it, an interrupt for each half), the halves handed out by
 * BSDRecGetData; the ADC's voltage measured (RMS).  The state is
 * bsStatus (shared with NewWave play, bsnwav.c).  The registers of the
 * functions, as in the asm:
 *
 *   BSDRecGetMaxProperties	out DR_cx the rate (44100), DR_dx the bits
 *				(high byte, 16) and channels (low, 2),
 *				DR_ax 0 (the channels are not swapped)
 *   BSDRecSetSampling		DR_bx rate, DR_cx low byte channels,
 *				DR_dx low byte bits; DR_cx out 0
 *   BSDRecStartRecording	DR_dx the buffer's size; out DR_cx 0, or
 *				1 if it could not
 *   BSDRecGetData		waits for a half (at most 500 ticks); out
 *				DR_cx 0 and the half just recorded: DR_farPtr
 *				its address, DR_ax its offset in the buffer,
 *				DR_dx the buffer's segment, DR_bx its
 *				size; DR_cx 1 after the wait (or a
 *				single half missed ... more than one
 *				half done: DR_cx the number of halves, 2 or
 *				more)
 *   BSRecordGetRMSValue	DR_ax the number of samples; out DR_cx 0 and
 *				DR_bx the swing of the signal, or DR_cx 1
 *				if the DAC or recording is busy
 *   BSDStopRecOrPlay		recording or NewWave play stopped, the
 *				buffer freed
 *
 * Port32: the buffer is conventional memory (bsd16.h), not a block the
 * 8237 reads over a page boundary (BSDMAGrenzen): it is given to DR_farPtr.
 */
#include "bsd16.h"
#include <string.h>
#include <timer.h>

byte bsStatus;
word bsRecSamplerate = 22050;
byte bsRecChannels = 1;
byte bsRecBits = 8;
volatile byte bsRecDataFlag;
volatile byte bsRecDataHalf;

/* BSDRecGetMaxProperties */
void BSDRecGetMaxProperties(DriverRegs *r)
{
    r->DR_cx = BSD_MAX_RATE;
    r->DR_dx = (word) (BSD_MAX_BITS << 8 | BSD_MAX_CHANNELS);
    r->DR_ax = BSD_STEREO_TOGGLE;
}

/*
 * BSDRecGetData: waits until a half is done; DR_cx 0 and the half
 * (the one the interrupt has not toggled to), 1 after 500 ticks without
 * one, the count if several halves were done (the writer, who should
 * have taken each, is behind).
 */
void BSDRecGetData(DriverRegs *r)
{
    word i;
    byte flag;

    for (i = 500; i; i--) {
	flag = bsRecDataFlag;
	if (flag) {
	    ghal_crit_enter();
	    bsRecDataFlag = 0;
	    ghal_crit_leave();
	    if (flag != 1) {
		r->DR_cx = flag;	/* overrun: how many */
		return;
	    }
	    r->DR_cx = 0;
	    r->DR_dx = secBuf.segment;
	    r->DR_bx = bufferO2;
	    r->DR_ax = bsRecDataHalf ? 0 : bufferO2;
	    r->DR_farPtr = (byte *) secBuf.ptr + r->DR_ax;
	    return;
	}
	TimerSleep(1);
    }
    r->DR_cx = 1;			/* BS_REC_GET_DATA_TIMEOUT */
}

/* BSRECISR: a half recorded; the next one is the other */
void BSRECISR(void)
{
    bsRecDataFlag++;
    bsRecDataHalf ^= 1;
}

/* BSDStopRecOrPlay: the DSP out of auto-initialization, the buffer
 * freed */
void BSDStopRecOrPlay(void)
{
    BSSecondUnlock();
    bsStatus = BS_STATE_IDLE;
}

/* BSDRecAllocateBuffer: the buffer of len bytes (not filled) */
static Boolean BSDRecAllocateBuffer(word len)
{
    bufferLen = len;
    if (ghal_dos_mem_alloc(len, GHAL_DOS_MEM_DMA, &secBuf) != GHAL_OK) {
	memset(&secBuf, 0, sizeof(secBuf));
	return TRUE;
    }
    return FALSE;
}

/* BSDRecProgramDMA: the 8237 over the buffer, writing it */
static Boolean BSDRecProgramDMA(void)
{
    if (ProgramDMADriver(bufferLen, 2))
	return TRUE;
    bufferFree = bufferLen;
    bufferMax = bufferLen;
    dacStatus = 0;
    bufferP2 = 0;
    bufferO2 = (word) (bufferLen >> 1);
    return FALSE;
}

/* BSDRecStartAI: the ADC in auto-initialized DMA, 8 or 16 bits, mono or
 * stereo, a block (a half) for each interrupt */
static void BSDRecStartAI(void)
{
    byte mode;
    word cx;

    if (bsRecBits == 16) {
	SBDWriteDSP(DSP_16BIT_INPUT, 0);
	mode = bsRecChannels == 1 ? DSP_MODE_16BIT_MONO :
	    DSP_MODE_16BIT_STEREO;
    } else {
	SBDWriteDSP(DSP_8BIT_INPUT, 0);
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
}

/* BSDRecStartRecording */
void BSDRecStartRecording(DriverRegs *r)
{
    word len = (word) r->DR_dx;

    if (dacStatus) {
	bsStatus = BS_STATE_IDLE;
	r->DR_cx = 1;
	return;
    }
    bsStatus = BSREC_STATE_PREPARE;
    bsRecDataFlag = 0;
    bsRecDataHalf = 0;
    if (BSDRecAllocateBuffer(len))
	goto error;
    if (BSDRecProgramDMA()) {
	BSSecondUnlock();
	goto error;
    }
    SBDWriteDSP(DSP_SET_INPUT_RATE, 0);
    SBDWriteDSP((byte) (bsRecSamplerate >> 8), 0);
    SBDWriteDSP((byte) bsRecSamplerate, 0);
    BSDRecStartAI();
    bsStatus = BSREC_STATE_RUN;
    r->DR_cx = 0;
    return;
error:
    bsStatus = BS_STATE_IDLE;
    r->DR_cx = 1;
}

/* BSDRecSetSampling */
void BSDRecSetSampling(DriverRegs *r)
{
    bsRecSamplerate = (word) r->DR_bx;
    bsRecChannels = (byte) r->DR_cx;
    bsRecBits = (byte) r->DR_dx;
    r->DR_cx = 0;
}

/*
 * BSRecordGetRMSValue: count samples read straight off the ADC (the
 * DSP's direct mode): the swing of the 8-bit samples above and below
 * the middle, added.
 */
void BSRecordGetRMSValue(DriverRegs *r)
{
    word count = (word) r->DR_ax, n;
    byte lo = 0x80, hi = 0x80, v;

    r->DR_bx = 0;
    if (dacStatus || bsStatus) {
	r->DR_cx = 1;			/* BSREC_RMS_ERROR */
	return;
    }
    bsStatus = BSREC_STATE_GET_RMS;
    n = count;
    do {
	SBDWriteDSP(DSP_RECORD_DIRECT, 0);
	v = SBDReadDSP(0);
	if (v < lo)
	    lo = v;
	if (v >= hi)
	    hi = v;
    } while (--n);
    r->DR_bx = (word) ((byte) (0x80 - lo) + (byte) (hi - 0x80));
    r->DR_cx = 0;			/* BSREC_RMS_OK */
    bsStatus = BS_STATE_IDLE;
}
