/*
 * soundblasterDAC.c -- the board's 8-bit DAC (the C port of
 * soundblasterDAC.asm and the DSP macros of soundblasterConstant.def):
 * the rate and format set, a stream attached and detached, the DSP
 * told to play the next block by DMA.
 *
 * Port32: the 8237 reads a mirror of the stream's buffer in
 * conventional memory (dmaBuffer, soundblaster.h), programmed over it
 * as the asm programmed it over the stream (single transfers, auto-
 * initialized, read from memory); SBDDACDMANextBlock copies the block
 * into it from the stream before the DSP is told to play it.
 *
 * Kept as the asm had them:
 *   - SBDDACGetFormatRange compares the format with the manufacturer
 *     ID, not with the format: only MANUFACTURER_ID_GEOWORKS' 8-bit PCM
 *     without a reference byte is found (4000-23000 Hz);
 *   - SBDDACFlushDAC disables DMA channel 0 (the mask of the channel
 *     shifted into the wrong register), not the board's;
 *   - an attach that fails after the channel was requested keeps the
 *     channel requested.
 */
#include "soundblaster.h"
#include <string.h>

byte DSPFormatCommand;
word maxTransferSize;
ghal_dos_mem dmaBuffer;
word dmaBufferPos;

/* DACFormatRange */
typedef struct {
    word DACFR_manufacturerID, DACFR_format, DACFR_min, DACFR_max;
} DACFormatRange;

static const DACFormatRange slowFormatList[] = {
    { MANUFACTURER_ID_GEOWORKS, DACSF_8_BIT_PCM, 4000, 23000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_8_BIT_PCM, 4000, 23000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_2_TO_1_ADPCM, 4000, 12000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_3_TO_1_ADPCM, 4000, 13000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_4_TO_1_ADPCM, 4000, 11000 }
};
#define NUM_FORMATS	(sizeof(slowFormatList) / sizeof(slowFormatList[0]))

/* the DSP's command of each SampleFormat (format and reference byte):
 * the one for the later blocks, the one for the first */
static const byte formatCommandTable[8] = {
    DSP_DMA_PCM_MODE, DSP_DMA_PCM_MODE,
    DSP_DMA_2_TO_1_ADPCM_MODE, DSP_DMA_2_TO_1_REF_MODE,
    DSP_DMA_3_TO_1_ADPCM_MODE, DSP_DMA_3_TO_1_REF_MODE,
    DSP_DMA_4_TO_1_ADPCM_MODE, DSP_DMA_4_TO_1_REF_MODE
};

/* SBDDACWriteDSP: a byte to the DSP once it takes one (at most times
 * polls; 0: 256) */
void SBDWriteDSP(byte value, byte times)
{
    do {
	if (!(ghal_io_in8(writeStatusPort) & 0x80))
	    break;
    } while (--times);
    ghal_io_out8(writeStatusPort, value);
}

/* SBDDACReadDSP: a byte from the DSP once it has one (at most times
 * polls) */
byte SBDReadDSP(byte times)
{
    do {
	if (ghal_io_in8(readStatusPort) & 0x80)
	    break;
    } while (--times);
    return ghal_io_in8(readDataPort);
}

/* SBDDACGetFormatRange: si, di the rates of a manufacturer's format;
 * 0, 0 if there are none */
static void GetFormatRange(word manufact, word format, word *min,
			   word *max)
{
    unsigned i;

    *min = *max = 0;
    for (i = 0; i < NUM_FORMATS; i++)
	if (slowFormatList[i].DACFR_manufacturerID == manufact &&
	    slowFormatList[i].DACFR_manufacturerID == format) {
	    *min = slowFormatList[i].DACFR_min;
	    *max = slowFormatList[i].DACFR_max;
	    return;
	}
}

/* SBDDACGetFormatSetting: the command of a SampleFormat, cx 1 the
 * first block's */
static byte GetFormatSetting(word format, word first)
{
    byte idx = (byte) ((byte) format * 2 + first);

    EC_ERROR_IF(idx >= 8, UNSUPORTED_DAC_FORMAT);
    return formatCommandTable[idx & 7];
}

/* SBDDACCheckSample: DR_dx the rate the DAC (DR_cx) can play of the
 * format (DR_ax manufacturer, DR_bx SampleFormat), 0 if none; DR_cx
 * the stream's size */
void SBDDACCheckSample(DriverRegs *r)
{
    word min, max, rate = (word) r->DR_dx;

    if ((word) r->DR_cx >= numOfDACs) {
	rate = 0;
    } else {
	GetFormatRange((word) r->DR_ax, (word) r->DR_bx, &min, &max);
	if (!max)
	    rate = 0;
	else if (rate < min)
	    rate = min;
	else if (rate > max)
	    rate = max;
    }
    r->DR_dx = rate;
    r->DR_cx = STANDARD_DAC_STREAM_SIZE;
}

/* SBDDACSetSample: the DAC set to the rate and format of
 * SBDDACCheckSample (the same registers); carry if it cannot */
Boolean SBDDACSetSample(DriverRegs *r)
{
    word rate, divisor, format = (word) r->DR_bx;

    if ((word) r->DR_cx >= numOfDACs)
	return TRUE;
    SBDDACCheckSample(r);
    rate = (word) r->DR_dx;
    if (!rate)
	return TRUE;
    /* the time constant: 256 - 1000000 / rate, the high byte of
     * 65536 - 256000000 / rate */
    divisor = (word) -(word) (256000000UL / rate);
    SBDWriteDSP(DSP_SET_RATE_DIVISOR, 25);
    SBDWriteDSP((byte) (divisor >> 8), 25);
    maxTransferSize = (word) (rate / 60);	/* a block a tick */
    DSPFormatCommand = GetFormatSetting(format, 1);
    interruptTransferMode = GetFormatSetting(format, 0);
    r->DR_dx = rate;
    r->DR_cx = STANDARD_DAC_STREAM_SIZE;
    return FALSE;
}

/* the DMA driver called, with interrupts off as the asm did */
static void DMACall(word fn, DriverRegs *r)
{
    ghal_crit_enter();
    (void) DMADriver(fn, r);
    ghal_crit_leave();
}

static byte ChannelMask(void)
{
    return (byte) (1 << (baseDMAChannel & 7));
}

/* SBDDACAttachToStream: the DAC (DR_cx) reads the stream (DR_bx);
 * carry if it cannot */
Boolean SBDDACAttachToStream(DriverRegs *r)
{
    StreamToken st = (StreamToken) r->DR_bx;
    StreamData *sd;
    DriverRegs s, d;
    word size;

    if ((word) r->DR_cx >= numOfDACs || !DMADriver)
	return TRUE;
    sd = StreamDataOf(st);
    size = (word) (sd->SD_max - SD_DATA_OFFSET);
    /* told whenever there is something on the stream */
    notifyStream = st;
    memset(&s, 0, sizeof(s));
    s.DR_ax = (word) STREAM_READ;
    s.DR_bx = st;
    s.DR_cx = 0;
    (void) StreamStrategy(DR_STREAM_SET_THRESHOLD, &s);
    memset(&s, 0, sizeof(s));
    s.DR_ax = SNT_READER | (SNE_DATA << SNT_EVENT_OFFSET) | SNM_ROUTINE;
    s.DR_bx = st;
    s.DR_farPtr = (void *) SBDDACReadNotification;
    (void) StreamStrategy(DR_STREAM_SET_NOTIFY, &s);
    /* the DMA channel ours, masked */
    memset(&d, 0, sizeof(d));
    d.DR_dx = (word) (ChannelMask() << 8 | ChannelMask());
    DMACall(DR_REQUEST_CHANNEL, &d);
    if ((byte) d.DR_dx)
	goto error;
    d.DR_dx = ChannelMask();
    DMACall(DR_DISABLE_DMA_REQUESTS, &d);
    /* (Port32) the mirror in conventional memory */
    if (dmaBuffer.ptr && dmaBuffer.size < size) {
	ghal_dos_mem_free(&dmaBuffer);
	memset(&dmaBuffer, 0, sizeof(dmaBuffer));
    }
    if (!dmaBuffer.ptr &&
	ghal_dos_mem_alloc(size, GHAL_DOS_MEM_DMA, &dmaBuffer) != GHAL_OK) {
	memset(&dmaBuffer, 0, sizeof(dmaBuffer));
	d.DR_dx = ChannelMask();
	DMACall(DR_RELEASE_CHANNEL, &d);
	goto error;
    }
    dmaBufferPos = 0;
    /* the whole buffer, again and again */
    memset(&d, 0, sizeof(d));
    d.DR_bx = dmaBuffer.segment;
    d.DR_si = 0;
    d.DR_cx = (word) (size - 1);
    d.DR_dx = (word) ((MODE_REGISTER_MASK(DMATM_SINGLE_TRANSFER, 0, 1,
					  DMATD_READ) << 8) |
		      (baseDMAChannel & 0xff));
    DMACall(DR_START_DMA_TRANSFER, &d);
    if ((word) d.DR_cx != (word) (size - 1))
	goto error;
    streamSegment = st;
    memset(&d, 0, sizeof(d));
    d.DR_dx = ChannelMask();
    DMACall(DR_ENABLE_DMA_REQUESTS, &d);
    return FALSE;
error:
    streamSegment = 0;
    return TRUE;
}

/* SBDDACDettachFromStream: the DAC (DR_cx) stopped and off its stream */
void SBDDACDettachFromStream(DriverRegs *r)
{
    DriverRegs d;
    StreamToken st;

    if ((word) r->DR_cx >= numOfDACs)
	return;
    ghal_crit_enter();
    st = streamSegment;
    streamSegment = 0;
    notifyStream = 0;
    if (st) {
	SBDWriteDSP(DSP_DMA_HALT, 25);
	memset(&d, 0, sizeof(d));
	d.DR_dx = ChannelMask();
	(void) DMADriver(DR_DISABLE_DMA_REQUESTS, &d);
	d.DR_dx = baseDMAChannel;
	(void) DMADriver(DR_STOP_DMA_TRANSFER, &d);
	d.DR_dx = ChannelMask();
	(void) DMADriver(DR_RELEASE_CHANNEL, &d);
	lastInterruptTransferLength = 0;
    }
    ghal_crit_leave();
}

/* SBDDACResetADPCM: the next block (once the stream ran empty) starts
 * with a reference byte again */
void SBDDACResetADPCM(DriverRegs *r)
{
    if ((word) r->DR_cx >= numOfDACs)
	return;
    if (dataOnStream)
	return;
    interruptTransferMode = DSPFormatCommand;
}

/* SBDDACFlushDAC: the DAC stopped */
void SBDDACFlushDAC(DriverRegs *r)
{
    DriverRegs d;

    if ((word) r->DR_cx >= numOfDACs)
	return;
    if (!streamSegment)
	return;
    memset(&d, 0, sizeof(d));
    d.DR_dx = 1;			/* (the asm: channel 0) */
    (void) DMADriver(DR_DISABLE_DMA_REQUESTS, &d);
    SBDWriteDSP(DSP_DMA_HALT, 25);
}

/*
 * SBDDACDMANextBlock: the DSP plays the next length bytes the 8237
 * reads, with command (the format's).  Port32: the block copied from
 * the stream into the mirror first.
 */
void SBDDACDMANextBlock(byte command, word length)
{
    if (streamSegment && dmaBuffer.ptr && length) {
	StreamData *sd = StreamDataOf(streamSegment);
	const byte *src = StreamBuffer(sd) + SD_DATA_OFFSET;
	byte *dst = dmaBuffer.ptr;
	word size = (word) (sd->SD_max - SD_DATA_OFFSET), n = length, k;

	while (n) {
	    k = (word) (size - dmaBufferPos);
	    if (k > n)
		k = n;
	    memcpy(dst + dmaBufferPos, src + dmaBufferPos, k);
	    dmaBufferPos = (word) (dmaBufferPos + k);
	    if (dmaBufferPos >= size)
		dmaBufferPos = 0;
	    n = (word) (n - k);
	}
    }
    SBDWriteDSP(command, 25);
    SBDWriteDSP((byte) (length - 1), 25);
    SBDWriteDSP((byte) ((word) (length - 1) >> 8), 25);
}
