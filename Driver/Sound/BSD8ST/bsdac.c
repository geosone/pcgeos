/*
 * bsdac.c -- the board's DAC (the C port of bsdac.asm and the DSP
 * macros of bsconst.def): the rate and format set, a stream attached
 * and detached, a DSP command written or read.
 *
 * The DAC of the BestSound drivers plays the stream through its own
 * secondary buffer (bswav.c), which the notification of the stream
 * (bsstream.c) fills and the interrupt (bswav.c, BSDACISR) plays
 * half by half in auto-initialized DMA; nothing is programmed per
 * block as in the Sound Blaster driver.
 *
 * Kept as the asm had them: an attach to a DAC the board does not have
 * (or while a stream is attached) does nothing and tells no error; the
 * format table has the 8-bit mono format of BestSound (dirksnd.h) beside
 * the PCM and ADPCM of the Sound Blaster, whose command (81h, set up by
 * BSPrepareMode) the DSP does not know, up to 23000 Hz; the formats of
 * the stereo and 16-bit mixer, NewWave play and recording (bsnwav.c,
 * bsrecord.c) are not formats of the DAC of this board (the table's
 * commands 82h .. 84h are there, no rates).
 *
 * The rate of SBDDACSetSample is also bsSampleRate (bsrecord.c), the
 * one the DSP is set to when the buffer is freed (bswav.c).
 *
 * Port32: an attach that fails after the stream was set up gives its
 * state back (the asm left streamState set, so that every later attach
 * did nothing).
 */
#include "bsd8st.h"
#include <string.h>

StreamToken streamSegment;
word dataOnStream;
byte DSPFormatCommand;
word streamSize;
word sampleRate;

word basePortAddress = DEFAULT_BASE_ADDRESS;
word baseInterruptLevel = DEFAULT_IRQ_LEVEL;
word baseDMAChannel = DEFAULT_DMA_CHANNEL;
/* the DSP's ports: offsets, the base added by SBDInitChipDSP */
word readStatusPort = SB_DSP_DATA_AVAILABLE;
word readDataPort = SB_DSP_DATA_READ;
word writeStatusPort = SB_DSP_DATA_WRITE;
word writeDataPort = SB_DSP_DATA_WRITE;
byte isrunning;
byte streamState;

/* DACFormatRange */
typedef struct {
    word DACFR_manufacturerID, DACFR_format, DACFR_min, DACFR_max;
} DACFormatRange;

static const DACFormatRange slowFormatList[] = {
    { MANUFACTURER_ID_GEOWORKS, DACSF_8_BIT_PCM, 4000, 23000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_8_BIT_PCM, 4000, 23000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_2_TO_1_ADPCM, 4000, 12000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_3_TO_1_ADPCM, 4000, 13000 },
    { MANUFACTURER_ID_CREATIVE_LABS, DACSF_4_TO_1_ADPCM, 4000, 11000 },
    { MANUFACTURER_ID_BSW, DACSF_8_BIT_MONO, 4000, 23000 },
    { MANUFACTURER_ID_BSW, DACSF_MIXER_TEST, 1, 5 }
};
#define NUM_FORMATS	(sizeof(slowFormatList) / sizeof(slowFormatList[0]))

/* the DSP's command of each SampleFormat (format and reference byte):
 * the one for the later blocks, the one for the first */
static const byte formatCommandTable[16] = {
    DSP_DMA_PCM_AI_MONO_LOW, DSP_DMA_PCM_AI_MONO_LOW,
    DSP_DMA_2_TO_1_ADPCM_MODE, DSP_DMA_2_TO_1_REF_MODE,
    DSP_DMA_3_TO_1_ADPCM_MODE, DSP_DMA_3_TO_1_REF_MODE,
    DSP_DMA_4_TO_1_ADPCM_MODE, DSP_DMA_4_TO_1_REF_MODE,
    0x81, 0x81,			/* 8-bit mono */
    0x82, 0x82,			/* 8-bit stereo */
    0x83, 0x83,			/* 16-bit mono (played as 8 bits) */
    0x84, 0x84			/* 16-bit stereo */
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

/* SBDDACGetFormatRange: the rates of a manufacturer's format; 0, 0 if
 * there are none */
static void GetFormatRange(word manufact, word format, word *min,
			   word *max)
{
    unsigned i;

    *min = *max = 0;
    for (i = 0; i < NUM_FORMATS; i++)
	if (slowFormatList[i].DACFR_manufacturerID == manufact &&
	    slowFormatList[i].DACFR_format == format) {
	    *min = slowFormatList[i].DACFR_min;
	    *max = slowFormatList[i].DACFR_max;
	    return;
	}
}

/* SBDDACGetFormatSetting: the command of a SampleFormat, first 1 the
 * first block's */
static byte GetFormatSetting(word format, word first)
{
    byte idx = (byte) ((byte) format * 2 + first);

    EC_ERROR_IF(idx >= 16, UNSUPORTED_DAC_FORMAT);
    return idx < 16 ? formatCommandTable[idx] : (byte) 0x81;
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
 * SBDDACCheckSample (the same registers); carry if it cannot.  While
 * the DAC is set (until the stream is detached) a second call changes
 * nothing and tells the rate set. */
Boolean SBDDACSetSample(DriverRegs *r)
{
    word rate, divisor, format = (word) r->DR_bx;

    if (!isrunning) {
	sampleRate = (word) r->DR_dx;
	bsSampleRate = sampleRate;
	SBDDACCheckSample(r);
	rate = (word) r->DR_dx;
	if (!rate)
	    return TRUE;
	DSPFormatCommand = GetFormatSetting(format, 0);
	/* the time constant: 256 - 1000000 / rate, the high byte of
	 * 65536 - 256000000 / rate */
	divisor = (word) -(word) (256000000UL / rate);
	SBDWriteDSP(DSP_SET_RATE_DIVISOR, 0);
	SBDWriteDSP((byte) (divisor >> 8), 0);
	sampleRate = rate;
	BSPrepareMode();
	isrunning = 1;
    }
    r->DR_dx = sampleRate;
    r->DR_cx = STANDARD_DAC_STREAM_SIZE;
    return FALSE;
}

/* SBDDACAttachToStream: the DAC (DR_cx) reads the stream (DR_bx): the
 * stream's reading end is told whenever there is something on it and
 * the secondary buffer is made (16K, 8237 over it); carry if it
 * cannot */
Boolean SBDDACAttachToStream(DriverRegs *r)
{
    StreamToken st = (StreamToken) r->DR_bx;
    StreamData *sd;
    DriverRegs s;
    word i;

    if ((word) r->DR_cx >= numOfDACs || !DMADriver || streamState)
	return FALSE;
    /* the DAC still busy with the last stream's rest */
    for (i = 10; dacStatus; ) {
	TimerSleep(6);
	if (!--i)
	    return TRUE;
    }
    sd = StreamDataOf(st);
    streamSegment = st;
    streamSize = (word) (sd->SD_max - SD_DATA_OFFSET);
    endeFlag = 0;
    streamState = 1;
    /* the buffer of the last stream freed, a new one made (the asm
     * made it after the notifier was set: data already on the stream
     * was then dropped) */
    for (i = 10; secBuf.ptr; ) {
	TimerSleep(1);
	if (!--i)
	    goto error;
    }
    if (BSSecondAlloc(0x4000))
	goto error;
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
    return FALSE;
error:
    streamSegment = 0;
    notifyStream = 0;
    streamState = 0;
    return TRUE;
}

/* SBDDACDettachFromStream: the DAC (DR_cx) played to its end and off
 * its stream: the rest of the buffer (a single transfer), then the
 * buffer freed.  It gives up after a while if the DSP does not end. */
void SBDDACDettachFromStream(DriverRegs *r)
{
    word cx, dx;

    (void) r;
    if (!streamState) {
	endeFlag = 0;
	return;
    }
    cx = 10;
    for (;;) {
	/* waitdsp */
	while (dacStatus) {
	    TimerSleep(10);
	    if (!--cx)
		return;
	}
	/* restwav: the buffer with data? */
	dx = bufferLen;
	cx = (word) (dx - bufferFree);
	if (!cx)
	    break;
	ghal_crit_enter();
	BSFillRest(cx);
	BSSingletransfer(cx);
	bufferFree = dx;
	ghal_crit_leave();
    }
    BSSecondUnlock();
    isrunning = 0;
    streamState = 0;
    streamSegment = 0;
    notifyStream = 0;
    endeFlag = dacStatus ? 1 : 0;
}

/* SBDDACResetADPCM: no reference byte (the asm cleared cl) */
void SBDDACResetADPCM(DriverRegs *r)
{
    (void) r;
}

/* SBDDACFlushDAC: nothing */
void SBDDACFlushDAC(DriverRegs *r)
{
    (void) r;
}
