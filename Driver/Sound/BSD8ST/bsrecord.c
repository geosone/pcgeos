/*
 * bsrecord.c -- recording (the C port of bsrecord.asm): the board's ADC
 * in auto-initialized DMA over a buffer (the 8237 writes it, an
 * interrupt for each half), the halves handed out by BSDRecGetData; the
 * ADC's voltage measured (RMS).  The state is bsStatus (shared with
 * NewWave play, bsnwav.c).  The registers of the functions, as in the
 * asm:
 *
 *   BSDRecGetMaxProperties	out DR_cx the rate (22050), DR_dx the bits
 *				(high byte, 8) and channels (low, 2), DR_ax 1
 *				(the channels are swapped)
 *   BSDRecSetSampling		DR_bx rate, DR_cx low byte channels,
 *				DR_dx low byte bits; DR_cx out 0
 *   BSDRecStartRecording	out DR_cx 0, or 1 if it could not; the
 *				buffer is 16K whatever DR_dx says
 *   BSDRecGetData		waits for a half (at most 200 ticks); out
 *				DR_cx 0 and the half just recorded: DR_farPtr
 *				its address, DR_ax its offset in the buffer,
 *				DR_dx the buffer's segment, DR_bx its
 *				size; DR_cx 1 after the wait; if the
 *				interrupt was ahead by more than one half:
 *				DR_cx the number of halves (the count is
 *				kept as the asm kept it)
 *   BSRecordGetRMSValue	DR_ax the number of samples; out DR_cx 0 and
 *				DR_bx the swing of the signal, or DR_cx 1
 *				if the DAC or recording is busy
 *   BSDStopRecOrPlay		recording or NewWave play stopped, the
 *				buffer freed
 *
 * The Sound Blaster Pro records 8 bits, in stereo only in its high speed
 * mode (the DSP's stereo input command, the mixer's filter register with
 * its input filter off; BSResetMode, bsnwav.c, puts them back).
 *
 * Port32: the buffer is conventional memory (bsd8st.h), not a block the
 * 8237 reads over a page boundary (BSDMAGrenzen): it is given to DR_farPtr.
 * A DMA channel that cannot be had fails the recording (the asm went
 * on without it).
 */
#include "bsd8st.h"
#include <string.h>
#include <timer.h>

byte bsStatus;
word bsSampleRate = 22050;
byte bsChannels = 1;
byte bsRecBits = 8;
volatile byte bsRecDataFlag;
volatile byte bsRecDataHalf;
byte filterState;

/* BSDRecGetMaxProperties */
void BSDRecGetMaxProperties(DriverRegs *r)
{
    r->DR_cx = BSD_MAX_RATE;
    r->DR_dx = (word) (BSD_MAX_BITS << 8 | BSD_MAX_CHANNELS);
    r->DR_ax = BSD_STEREO_TOGGLE;
}

/*
 * BSDRecGetData: waits until a half is done; DR_cx 0 and the half
 * (the one the interrupt has not toggled to), 1 after 200 ticks without
 * one, the count if several halves were done (the writer, who should
 * have taken each, is behind; the count stays).
 */
void BSDRecGetData(DriverRegs *r)
{
    word i;
    byte flag;

    for (i = 200; i; i--) {
	flag = bsRecDataFlag;
	if (flag) {
	    if (flag != 1) {
		r->DR_cx = flag;	/* overrun: how many */
		return;
	    }
	    ghal_crit_enter();
	    bsRecDataFlag = 0;
	    ghal_crit_leave();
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

/* BSDRecSetTimeConst: the DSP's time constant, 256 - 1000000 / rate, of
 * the rate (twice that for stereo: the samples of both channels) */
void BSDRecSetTimeConst(void)
{
    word rate = bsSampleRate, divisor;

    if (bsChannels != 1)
	rate <<= 1;
    divisor = (word) -(word) (256000000UL / rate);
    SBDWriteDSP(DSP_SET_RATE_DIVISOR, 0);
    SBDWriteDSP((byte) (divisor >> 8), 0);
}

/* BSDRecSetTransferSize: the block of the auto-initialized DMA, a half */
void BSDRecSetTransferSize(void)
{
    word cx = (word) (bufferO2 - 1);

    SBDWriteDSP(DSP_SET_BLOCK_SIZE, 0);
    SBDWriteDSP((byte) cx, 0);
    SBDWriteDSP((byte) (cx >> 8), 0);
}

/* BSDRecStartRecording */
void BSDRecStartRecording(DriverRegs *r)
{
    byte cmd = DSP_RECORD_PCM_INPUT_AI, hs = 0;

    if (dacStatus)
	goto error;
    bsStatus = BSREC_STATE_PREPARE;
    bsRecDataFlag = 0;
    bsRecDataHalf = 0;
    if (BSDRecAllocateBuffer(0x4000))
	goto error;
    if (bsChannels == 2) {
	SBDWriteDSP(DSP_STEREO_INPUT, 0);
	hs = 1;
	cmd = DSP_DMA_PCM_AI_INPUT_HIGH;
    }
    hsFlag = hs;
    DSPFormatCommand = cmd;
    if (BSDRecProgramDMA()) {
	BSSecondUnlock();
	goto error;
    }
    BSDRecSetTimeConst();
    if (bsChannels == 2) {
	/* the mixer's input filter off */
	ghal_io_out8((word) (basePortAddress + SB_MIXER_ADDRESS),
		     MIXER_FILTER);
	filterState = ghal_io_in8((word) (basePortAddress + SB_MIXER_DATA));
	ghal_io_out8((word) (basePortAddress + SB_MIXER_DATA),
		     (byte) (filterState | 0x20));
    }
    BSDRecSetTransferSize();
    SBDWriteDSP(DSPFormatCommand, 0);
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
    bsSampleRate = (word) r->DR_bx;
    bsChannels = (byte) r->DR_cx;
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
