/*
 * bswav.c -- the secondary buffer and the DAC's interrupt (the C port
 * of bswav.asm): the buffer of the 8237 (16K for the DAC of the sound
 * library, the callers' for recording and NewWave), the stream copied
 * into it, the DSP started in auto-initialized DMA over it and the
 * interrupt at each half done.
 *
 * The state of a buffer: bufferFree bytes of it are free (to be written
 * or, for recording, not yet recorded) from bufferP2 on; dacStatus is 0
 * (the DSP is not running), 1 (it plays the first half), 2 (the second)
 * or 3 (it ends: the last single transfer or the exit of auto-
 * initialization).
 *
 * Port32: the buffer is conventional memory the 8237 reads and writes
 * (see bsd16.h; BSDMAGrenzen is not needed), filled with silence at its
 * allocation (the asm filled it up to the flags register it had in cx
 * after MemAlloc); a failure of the DMA programming is an error of the
 * allocation (the asm went on); tempDMAChannel starts as the DMA
 * channel (it started 0: a stop without a buffer set the channel to 0).
 */
#include "bsd16.h"
#include <string.h>
#include <timer.h>

ghal_dos_mem secBuf;
word bufferLen = 2;
word bufferO2;
word bufferP2;
word bufferFree;
word bufferMax = 1;
byte dacStatus;
byte endeFlag;
byte blockISR;
word DSPVersion;
byte hsFlag;
byte bsInterleave = 1;
byte singleCommand = DSP_DMA_PCM_MODE;
byte stopCommand = DSP_EXIT_AUTOINIT;
word tempDMAChannel = DEFAULT_DMA_CHANNEL;
word highDMAChannel = DEFAULT_HIGH_DMA_CHANNEL;

/* the DMA driver called, with interrupts off as the asm did */
static void DMACall(word fn, DriverRegs *r)
{
    ghal_crit_enter();
    (void) DMADriver(fn, r);
    ghal_crit_leave();
}

/*
 * BSPrepareMode: the DSP's commands for the format (DSPFormatCommand)
 * and rate (sampleRate) set.  The formats up to 7Fh are the Sound
 * Blaster's own; 81h (8-bit mono) plays in auto-initialized DMA: up to
 * 23000 Hz as it is, over that, as the DSP version 2.00 has to, at half
 * the rate with every second byte (bsInterleave).  (The asm read the
 * DSP's version and then overwrote it with 2.00; the paths of a newer
 * DSP are kept, they are not taken.)
 */
void BSPrepareMode(void)
{
    byte al = DSPFormatCommand, ah, cl, ch;
    word bx = 0x200, dx = sampleRate;

    hsFlag = 0;
    bsInterleave = 1;
    if (al <= 0x7f)
	return;
    if (al != 0x81)
	return;
    ah = DSP_DMA_PCM_AI_MONO_LOW;
    cl = DSP_DMA_PCM_MODE;
    ch = DSP_EXIT_AUTOINIT;
    if (dx >= 23000) {
	if (bx <= 0x200) {
	    dx >>= 1;
	    sampleRate = dx;
	    bsInterleave = 2;
	} else {
	    cl = DSP_DMA_HIGH_SPEED;
	    ch = 0;
	    if ((bx >> 8) <= 3) {
		hsFlag = 1;
		ah = DSP_DMA_PCM_AI_MONO_HIGH;
	    } else {
		SBDWriteDSP(DSP_SET_SAMPLE_RATE, 0);
		SBDWriteDSP((byte) (dx >> 8), 0);
		SBDWriteDSP((byte) dx, 0);
		cl = DSP_EXIT_AUTOINIT;
		ch = ah;
	    }
	}
    }
    singleCommand = cl;
    stopCommand = ch;
    DSPFormatCommand = ah;
}

/* BSFillRest: count bytes of silence from bufferP2 on (not over the
 * buffer's end): unsigned 8-bit samples 80h, signed 16-bit ones 0 */
void BSFillRest(word count)
{
    byte *p = secBuf.ptr, fill = bsRecBits == 16 ? 0 : 0x80;
    word si = bufferP2;

    if (!p)
	return;
    while (count && si < bufferLen) {
	p[si++] = fill;
	count--;
    }
}

/*
 * ProgramDMADriver: the 8237 over the buffer, single transfers in auto-
 * initialization, mode 0 read (play), 2 write (record); 16-bit samples
 * use the high DMA channel (the H of BLASTER) counting words.  TRUE if
 * the channel is not free.
 */
Boolean ProgramDMADriver(word len, word mode)
{
    DriverRegs d;
    byte mask, dir;
    word ax, cx;

    tempDMAChannel = baseDMAChannel;
    if (bsRecBits == 16)
	baseDMAChannel = highDMAChannel;
    mask = (byte) (1 << (baseDMAChannel & 7));
    memset(&d, 0, sizeof(d));
    d.DR_dx = (word) (mask << 8 | mask);
    DMACall(DR_REQUEST_CHANNEL, &d);
    if ((byte) d.DR_dx)
	return TRUE;
    memset(&d, 0, sizeof(d));
    d.DR_dx = mask;
    DMACall(DR_DISABLE_DMA_REQUESTS, &d);
    ax = len;
    if ((byte) baseDMAChannel >= 4)
	ax >>= 1;			/* words */
    dir = mode == 2 ? DMATD_WRITE : DMATD_READ;
    ax--;
    memset(&d, 0, sizeof(d));
    d.DR_bx = secBuf.segment;
    d.DR_si = 0;
    d.DR_cx = ax;
    d.DR_dx = (word) ((MODE_REGISTER_MASK(DMATM_SINGLE_TRANSFER, 0, 1, dir)
		       << 8) | (baseDMAChannel & 0xff));
    DMACall(DR_START_DMA_TRANSFER, &d);
    cx = (word) d.DR_cx;
    if (cx == ax)
	cx++;				/* the length programmed is l - 1 */
    if ((byte) baseDMAChannel >= 4)
	cx <<= 1;
    bufferLen = cx;
    memset(&d, 0, sizeof(d));
    d.DR_dx = mask;
    DMACall(DR_ENABLE_DMA_REQUESTS, &d);
    return FALSE;
}

/* BSSecondAlloc: the buffer of len bytes made, if there is none, and
 * the 8237 over it (mode read); TRUE if it cannot */
Boolean BSSecondAlloc(word len)
{
    if (secBuf.ptr)
	return FALSE;
    bufferLen = len;
    if (ghal_dos_mem_alloc(len, GHAL_DOS_MEM_DMA, &secBuf) != GHAL_OK) {
	memset(&secBuf, 0, sizeof(secBuf));
	return TRUE;
    }
    memset(secBuf.ptr, bsRecBits == 16 ? 0 : 0x80, len);
    if (ProgramDMADriver(len, 0)) {
	ghal_dos_mem_free(&secBuf);
	memset(&secBuf, 0, sizeof(secBuf));
	return TRUE;
    }
    bufferFree = bufferLen;
    bufferMax = bufferLen;
    dacStatus = 0;
    bufferP2 = 0;
    bufferO2 = (word) (bufferLen >> 1);
    return FALSE;
}

/* BSGetDSPVersion: the DSP's version into DSPVersion */
void BSGetDSPVersion(void)
{
    byte hi, lo;

    SBDWriteDSP(DSP_GET_VERSION, 0);
    hi = SBDReadDSP(0);
    lo = SBDReadDSP(0);
    DSPVersion = (word) (hi << 8 | lo);
}

/* BSSetSamplerate: nothing but the DSP's version (it never failed) */
Boolean BSSetSamplerate(void)
{
    BSGetDSPVersion();
    return FALSE;
}

/* BSSingletransfer: the DSP plays count bytes once (the rest of the
 * buffer at the end of a stream) */
void BSSingletransfer(word count)
{
    byte cmd, state = 0;

    hsFlag = 0;
    if (DSPFormatCommand == DSP_DMA_PCM_AI_MONO_LOW) {
	cmd = DSP_DMA_PCM_MODE;
    } else {
	cmd = singleCommand;
	if (!count) {
	    dacStatus = 0;
	    return;
	}
    }
    count--;
    SBDWriteDSP(cmd, 0);
    SBDWriteDSP((byte) count, 0);
    SBDWriteDSP((byte) (count >> 8), 0);
    state = 3;
    dacStatus = state;
}

/*
 * BSSecondWrite: count bytes of the stream (from the reader's offset
 * *si, moved on) into the free part of the buffer from bufferP2 on,
 * every bsInterleave'th byte; returns the bytes taken off the stream.
 * The DSP is started once the buffer is full and it is not running.
 */
word BSSecondWrite(StreamData *sd, word *si, word count)
{
    word cx, bytes, di, pos = *si;
    byte il, shift, *dst;
    const byte *src;

    ghal_crit_enter();
    if (!secBuf.ptr) {
	ghal_crit_leave();
	return count;
    }
    il = bsInterleave;
    shift = (byte) (il - 1);
    cx = (word) (count >> shift);	/* the bytes it makes in the buffer */
    if (cx > bufferFree)
	cx = bufferFree;
    bufferFree = (word) (bufferFree - cx);
    bytes = (word) (cx << shift);
    di = bufferP2;
    dst = secBuf.ptr;
    src = StreamBuffer(sd);
    cx = bytes;
    if (cx) {
	word prev;

	do {
	    if (di >= bufferLen)
		di = (word) (di - bufferLen);
	    if (pos >= sd->SD_max)
		pos = (word) (pos - sd->SD_max + SD_DATA_OFFSET);
	    dst[di++] = src[pos];
	    pos = (word) (pos + il);
	    prev = cx;
	    cx = (word) (cx - il);
	} while (prev > il);
    }
    bufferP2 = di;
    *si = pos;
    if (!dacStatus && !bufferFree)
	BSAutoInitStart();
    ghal_crit_leave();
    return bytes;
}

/* BSAutoInitStart: the buffer is full, the DSP plays it in auto-
 * initialized DMA, an interrupt for each half */
void BSAutoInitStart(void)
{
    word cx;

    dacStatus = 1;
    bufferP2 = 0;
    bufferFree = 0;
    cx = (word) (bufferO2 - 1);
    SBDWriteDSP(DSP_SET_BLOCK_SIZE, 0);
    SBDWriteDSP((byte) cx, 0);
    SBDWriteDSP((byte) (cx >> 8), 0);
    SBDWriteDSP(DSPFormatCommand, 0);
}

/*
 * BSDACISR: a half of the buffer played.  If the writer had filled the
 * other (bufferFree was 0), the halves swap and the next one is for the
 * writer; if it had not, the DSP's auto-initialization is ended after
 * the half it plays now (silence for what was not written, dacStatus 3)
 * and the interrupt after that one sets dacStatus 0.
 */
void BSDACISR(void)
{
    word cx, ax, dx;
    byte al;

    blockISR = 1;
    if (!streamState) {
	SBDWriteDSP(DSP_DMA_HALT, 0);
	return;
    }
    al = dacStatus;
    if (!al)
	return;
    if (al == 3) {
	dacStatus = 0;
	bufferP2 = 0;
	bufferFree = bufferLen;
	BSResetDMA();
	BSPumpStream();
	return;
    }
    cx = bufferO2;
    ax = (word) (bufferFree + cx);	/* the half is free again */
    bufferFree = ax;
    dx = bufferLen;
    ax = (word) (ax - cx);
    if (ax) {
	/* the writer was too slow */
	bufferFree = dx;
	dacStatus = 3;
	BSFillRest(ax);
	if (hsFlag) {
	    (void) SBDInitChipDSP();
	    hsFlag = 0;
	    dacStatus = 0;
	} else {
	    SBDWriteDSP(DSP_EXIT_AUTOINIT, 0);
	}
	blockISR = 0;
	return;
    }
    /* swapdacstate: the next write goes to the half just played */
    al = (byte) (dacStatus ^ 3);
    dacStatus = al;
    dx = 0;
    if (al == 1)
	dx = cx;
    bufferP2 = dx;
    BSPumpStream();
}

/*
 * BSSecondUnlock: the DSP out of auto-initialization (after a while for
 * it to end), the DMA channel stopped and given back, the buffer freed;
 * 8-bit samples and the 8-bit DMA channel again.
 */
void BSSecondUnlock(void)
{
    DriverRegs d;
    byte mask;

    if (secBuf.ptr) {
	SBDWriteDSP(bsRecBits == 16 ? DSP_EXIT_AI16 : DSP_EXIT_AI8, 0);
	TimerSleep(30);
	mask = (byte) (1 << (baseDMAChannel & 7));
	memset(&d, 0, sizeof(d));
	d.DR_dx = mask;
	DMACall(DR_DISABLE_DMA_REQUESTS, &d);
	d.DR_dx = baseDMAChannel;
	DMACall(DR_STOP_DMA_TRANSFER, &d);
	d.DR_dx = mask;
	DMACall(DR_RELEASE_CHANNEL, &d);
	ghal_dos_mem_free(&secBuf);
	memset(&secBuf, 0, sizeof(secBuf));
    }
    bsRecBits = 8;
    baseDMAChannel = tempDMAChannel;
}

/*
 * BSResetDMA: the 8237 over the start of the buffer again (the channel
 * is ours already): after the DSP's auto-initialization ended on an
 * underrun the controller stands at the half after the last one played,
 * and the next start begins at the start of the buffer.
 */
void BSResetDMA(void)
{
    DriverRegs d;
    byte mask;
    word len = bufferLen;

    mask = (byte) (1 << (baseDMAChannel & 7));
    memset(&d, 0, sizeof(d));
    d.DR_dx = mask;
    DMACall(DR_DISABLE_DMA_REQUESTS, &d);
    if ((byte) baseDMAChannel >= 4)
	len >>= 1;
    len--;
    memset(&d, 0, sizeof(d));
    d.DR_bx = secBuf.segment;
    d.DR_si = 0;
    d.DR_cx = len;
    d.DR_dx = (word) ((MODE_REGISTER_MASK(DMATM_SINGLE_TRANSFER, 0, 1,
					  DMATD_READ) << 8) |
		      (baseDMAChannel & 0xff));
    DMACall(DR_START_DMA_TRANSFER, &d);
    memset(&d, 0, sizeof(d));
    d.DR_dx = mask;
    DMACall(DR_ENABLE_DMA_REQUESTS, &d);
}
