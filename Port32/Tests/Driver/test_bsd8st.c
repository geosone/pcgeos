/*
 * test_bsd8st.c -- the BestSound Sound Blaster Pro driver of dos32
 * (Driver/Sound/BSD8ST, the C port of Breadbox's bsd8st) on QEMU's Sound
 * Blaster at 220h, IRQ 5, DMA 1, with the DSP of a Pro (3.02: the
 * Pro's mixer, stereo in the high speed mode), and its OPL2, both to an audio
 * backend of none (ctest under Port32/tools/dosrun.sh with DOSRUN_SB16:
 * nothing is heard), with the DMA driver (Driver/DMA/DOSReal):
 *   - the driver as the sound driver: voices, a DAC, notes on the FM
 *     chip, a sample stream of the sound library through its secondary
 *     buffer (the interrupts of the board counted beside the driver's
 *     handler, the 8237's channel 1 reading);
 *   - the mixer of the Pro (DSP 3.02): 9 values, the registers of the
 *     chip written and read back (QEMU keeps them);
 *   - recording, mono and in stereo (QEMU's SB16 has no ADC: the DSP is
 *     told, the wait for a half runs out; with a recording board the
 *     halves are taken one after the other, the 8237 writing);
 *   - NewWave play: the halves of the buffer filled by the caller, paused
 *     and continued, in mono and in stereo (the high speed mode: the
 *     mixer's output register with its stereo bit, which the end of the
 *     play puts back).
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <sound.h>
#include <Internal/soundDrv.h>
#undef DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT
#include <dirksnd.h>
#include <heap.h>
#include <thread.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char sound_geode[], stream_geode[], bsd8st_geode[],
    dosreal_geode[];
extern const unsigned long sound_geode_size, stream_geode_size,
    bsd8st_geode_size, dosreal_geode_size;

#define SB_IRQ		5

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static GeodeHandle snd;
static DriverInfoStruct *dis;

/* the library's routines by entry number (Library/Sound/sound32.gp) */
#define E(n, f)	((__typeof__(&f)) ProcGetLibraryEntry(snd, (n)))
#define S_AllocMusicNote	E(9, SoundAllocMusicNote)
#define S_PlayMusicNote		E(10, SoundPlayMusicNote)
#define S_FreeMusicNote		E(13, SoundFreeMusicNote)
#define S_AllocSampleStream	E(20, SoundAllocSampleStream)
#define S_FreeSampleStream	E(21, SoundFreeSampleStream)
#define S_PlayToSampleStream	E(22, SoundPlayToSampleStream)
#define S_EnableSampleStream	E(23, SoundEnableSampleStream)
#define S_DisableSampleStream	E(24, SoundDisableSampleStream)
#define S_SynthDriverInfo	E(35, SoundSynthDriverInfo)
#define S_SampleDriverInfo	E(36, SoundSampleDriverInfo)

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the board's interrupts, counted beside the driver's handler */
static volatile unsigned irqs;
static volatile uint64_t firstIrq, lastIrq;
static volatile word dmaMin = 0xffff, dmaMax;
static word DmaCount(int ch);

static void CountIrq(void *ctx)
{
    uint64_t now = ghal_time_monotonic_ns();

    (void) ctx;
    if (!irqs++)
	firstIrq = now;
    lastIrq = now;
    {
	word c = DmaCount(1);

	if (c < dmaMin)
	    dmaMin = c;
	if (c > dmaMax)
	    dmaMax = c;
    }
}

/* the 8237's current count of an 8-bit channel (1) or 16-bit (5) */
static word DmaCount(int ch)
{
    word c;
    int cnt = ch < 4 ? 1 + ch * 2 : 0xc2 + (ch - 4) * 4;
    int ff = ch < 4 ? 0x0c : 0xd8;

    ghal_crit_enter();
    ghal_io_out8(ff, 0);			/* the flip-flop */
    c = ghal_io_in8(cnt);
    c = (word) (c | ghal_io_in8(cnt) << 8);
    ghal_crit_leave();
    return c;
}

static Boolean Call(word fn, DriverRegs *r)
{
    return DriverCall(dis, fn, r);
}

static void PlayNote(InstrumentPatch inst, word freq, word vol, word ms,
		     MemHandle *mh)
{
    CHECK(S_AllocMusicNote(inst, IT_STANDARD_TABLE, freq, vol,
			      SSDTT_MSEC, ms, mh) == SOUND_ERROR_NO_ERRORS);
    CHECK(S_PlayMusicNote(*mh, SP_STANDARD, 1, UNLOCK_ON_EOS) ==
	  SOUND_ERROR_NO_ERRORS);
}

/* a register of the mixer chip, through the board's ports */
static byte MixerReg(byte reg)
{
    ghal_io_out8(0x224, reg);
    return ghal_io_in8(0x225);
}

static void TestSampleStream(unsigned bytes)
{
    static byte sq[48000];
    SampleFormatDescription d;
    MemHandle mh;
    ghal_irq_source *src = NULL;
    uint64_t t0, t1;
    word c0, c1;
    size_t i;
    double played;

    for (i = 0; i < sizeof(sq); i++)
	sq[i] = (byte) ((i / 20) % 2 ? 0x80 + 64 : 0x80 - 64);
    irqs = 0;
    CHECK(ghal_irq_attach(GHAL_IRQ_HW(SB_IRQ), CountIrq, NULL, &src) ==
	  GHAL_OK);
    CHECK(S_AllocSampleStream(&mh) == 0);
    CHECK(S_EnableSampleStream(mh, SP_STANDARD, 22050, 0,
				  DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET) == 0);
    d.SFD_manufact = 0;
    d.SFD_format = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
    d.SFD_rate = 22050;
    d.SFD_playFlags = DACPF_CATENATE;
    c0 = DmaCount(1);
    t0 = ghal_time_monotonic_ns();
    /* more than the buffer holds (16K): the writer waits for the halves */
    CHECK(S_PlayToSampleStream(mh, (const word *) sq, bytes, &d) == 0);
    t1 = ghal_time_monotonic_ns();
    TimerSleep(10);
    c1 = DmaCount(1);
    printf("dac: written in %u ms, DMA count %04x -> %04x\n",
	   (unsigned) ((t1 - t0) / 1000000), c0, c1);
    printf("dac: DMA count at the interrupts %04x - %04x\n", dmaMin, dmaMax);
    CHECK(dmaMin != dmaMax);		/* the 8237 reads */
    (void) c0;
    (void) c1;
    TimerSleep(120);			/* the rest played */
    played = irqs ? (double) (lastIrq - firstIrq) / 1e9 : 0;
    printf("dac: %u interrupts in %.2f s\n", irqs, played);
    /* 48000 bytes at 22050 Hz are 2.2 s: the halves (8192 bytes, 0.37
     * s) and the rest in a single transfer */
    CHECK(irqs >= 5 && irqs <= 9);
    CHECK(played > 1.4 && played < 2.6);
    CHECK(t1 - t0 > 600000000ull && t1 - t0 < 2400000000ull);
    S_DisableSampleStream(mh);
    S_FreeSampleStream(mh);
    if (src)
	(void) ghal_irq_detach(src);
}

static void TestMixer(void)
{
    DriverRegs r;
    word n, i;
    byte a;

    /* the Pro's mixer: 9 values, DSP 3.02 */
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSMIXER_GET_CAP, &r));
    printf("mixer: %u values, DSP %04x\n", (unsigned) r.DR_cx,
	   (unsigned) r.DR_dx);
    CHECK(r.DR_cx == 9 && r.DR_dx == 0x302);
    n = (word) r.DR_cx;
    /* every value described, tokens different */
    for (i = 0; i < n; i++) {
	memset(&r, 0, sizeof(r));
	r.DR_dx = i;
	CHECK(!Call(DRE_BSMIXER_SPEC_VALUE, &r));
	CHECK(r.DR_bx != 0 && r.DR_ax != 0);
    }
    memset(&r, 0, sizeof(r));
    r.DR_dx = 0;
    CHECK(!Call(DRE_BSMIXER_SPEC_VALUE, &r));
    CHECK(r.DR_bx == 1 && r.DR_ax == 255 && (byte) r.DR_cx == 1 &&
	  (byte) (r.DR_dx >> 8) == 0xc0);
    memset(&r, 0, sizeof(r));
    r.DR_dx = n;				/* one more than there are */
    CHECK(Call(DRE_BSMIXER_SPEC_VALUE, &r));
    /* master volume (token 1: register 22h, a nibble for each side) */
    memset(&r, 0, sizeof(r));
    r.DR_dx = 1;
    r.DR_ax = 0x50a8;
    CHECK(!Call(DRE_BSMIXER_SET_VALUE, &r));
    a = MixerReg(0x22);
    printf("mixer: master %02x\n", a);
    CHECK((a & 0xe0) == 0xa0 && (a & 0x0e) == 0x04);
    memset(&r, 0, sizeof(r));
    r.DR_dx = 1;
    CHECK(!Call(DRE_BSMIXER_GET_VALUE, &r));
    printf("mixer: master value %04x\n", (unsigned) r.DR_ax);
    CHECK((r.DR_ax & 0xe0) == 0xa0 && ((r.DR_ax >> 8) & 0xe0) == 0x40);
    /* the CD (token 3: register 28h) */
    memset(&r, 0, sizeof(r));
    r.DR_dx = 3;
    r.DR_ax = 0x2040;
    CHECK(!Call(DRE_BSMIXER_SET_VALUE, &r));
    printf("mixer: cd %02x\n", MixerReg(0x28));
    CHECK((MixerReg(0x28) & 0xe0) == 0x40);
    /* the input filter (token 10: a switch, bit 5 of register 0Ch) */
    memset(&r, 0, sizeof(r));
    r.DR_dx = 10;
    r.DR_ax = 1;
    CHECK(!Call(DRE_BSMIXER_SET_VALUE, &r));
    printf("mixer: filter register %02x\n", MixerReg(0x0c));
    memset(&r, 0, sizeof(r));
    r.DR_dx = 10;
    CHECK(!Call(DRE_BSMIXER_GET_VALUE, &r));
    CHECK((r.DR_ax & 0xff) == 1);
    /* a token the chip has not (the SB16's gain) */
    memset(&r, 0, sizeof(r));
    r.DR_dx = 18;
    CHECK(Call(DRE_BSMIXER_GET_VALUE, &r));
    /* sub tokens: the input sources (the 3 of register 0Ch) */
    memset(&r, 0, sizeof(r));
    r.DR_cx = 12;
    r.DR_dx = 2;
    CHECK(!Call(DRE_BSMIXER_GET_SUB_TOKEN, &r));
    CHECK(r.DR_ax == 3);
    memset(&r, 0, sizeof(r));
    r.DR_cx = 10;
    r.DR_dx = 1;
    CHECK(!Call(DRE_BSMIXER_GET_SUB_TOKEN, &r));
    CHECK(r.DR_ax == 34);
    /* the texts */
    {
	char t[40];

	memset(&r, 0, sizeof(r));
	r.DR_cx = 50;
	r.DR_farPtr = t;
	CHECK(!Call(DRE_BSMIXER_TOKEN_TO_TEXT, &r));
	CHECK(!strcmp(t, "Eingangsquelle"));
	r.DR_cx = 7;
	CHECK(!Call(DRE_BSMIXER_TOKEN_TO_TEXT, &r));
	CHECK(!strcmp(t, "unknown"));
    }
    /* the reset: the registers back to their defaults */
    memset(&r, 0, sizeof(r));
    r.DR_dx = 0;
    CHECK(!Call(DRE_BSMIXER_SET_VALUE, &r));
    printf("mixer: after the reset %02x\n", MixerReg(0x22));
    CHECK(MixerReg(0x22) != a);
    CHECK(!Call(DRE_BSMIXER_SET_DEFAULT, &r));
}

/* the halves of a recording taken for 0.8 s; out: how many, the buffer's
 * half size */
static void TestRecord(byte bits, byte channels, word rate, word size,
		       int dmaCh)
{
    DriverRegs r;
    word c0, c1;
    unsigned halves = 0, tries, lastOff = 0xffff, alternate = 1;
    int noAdc = 0;
    ghal_irq_source *src = NULL;

    irqs = 0;
    CHECK(ghal_irq_attach(GHAL_IRQ_HW(SB_IRQ), CountIrq, NULL, &src) ==
	  GHAL_OK);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSREC_GET_MAX_PROPERTIES, &r));
    CHECK(r.DR_cx == 22050 && r.DR_dx == (8 << 8 | 2) && r.DR_ax == 1);
    memset(&r, 0, sizeof(r));
    r.DR_bx = rate;
    r.DR_cx = channels;
    r.DR_dx = bits;
    CHECK(!Call(DRE_BSREC_SET_SAMPLING, &r));
    CHECK(r.DR_cx == 0);
    memset(&r, 0, sizeof(r));
    r.DR_dx = size;
    c0 = DmaCount(dmaCh);
    CHECK(!Call(DRE_BSREC_START_RECORDING, &r));
    CHECK(r.DR_cx == 0);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_STATUS, &r));
    CHECK((byte) r.DR_cx == 2);			/* BSREC_STATE_RUN */
    for (tries = 0; tries < 6; tries++) {
	memset(&r, 0, sizeof(r));
	CHECK(!Call(DRE_BSREC_GET_DATA, &r));
	if (r.DR_cx != 0) {
	    printf("record: get data %u\n", (unsigned) r.DR_cx);
	    /* 1: the wait ran out (QEMU's SB16 has no ADC: the DSP
	     * is told, the 8237 never writes, no interrupt comes) */
	    CHECK(r.DR_cx == 1 && !halves);
	    noAdc = 1;
	    break;
	}
	halves++;
	CHECK(r.DR_bx == size / 2);
	CHECK(r.DR_farPtr != NULL);
	CHECK(r.DR_ax == 0 || r.DR_ax == size / 2);
	if (lastOff != 0xffff && lastOff == r.DR_ax)
	    alternate = 0;
	lastOff = r.DR_ax;
    }
    c1 = DmaCount(dmaCh);
    printf("record %u bits %u ch %u Hz: %u halves, %u interrupts, DMA %04x"
	   " -> %04x\n", bits, channels, rate, halves, irqs, c0, c1);
    if (!noAdc) {
	CHECK(halves >= 4);
	CHECK(alternate);
	CHECK(irqs >= halves);
	CHECK(c0 != c1);
    } else
	CHECK(!halves && !irqs);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_STOP_REC_OR_PLAY, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_STATUS, &r));
    CHECK(r.DR_cx == 0);
    CHECK(!(MixerReg(0x0e) & 2));		/* stereo off again */
    if (src)
	(void) ghal_irq_detach(src);
}

/* the ADC's swing, directly */
static void TestRms(void)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = 50;
    CHECK(!Call(DRE_BSREC_GET_RMS_VALUE, &r));
    printf("rms: status %u value %u\n", (unsigned) r.DR_cx,
	   (unsigned) r.DR_bx);
    CHECK(r.DR_cx == 0);
}

/* NewWave play: the caller fills the halves; counts of the halves played;
 * pause and continue */
static void TestNewWave(byte bits, byte channels, word rate, word size,
			int dmaCh)
{
    DriverRegs r;
    byte *buf;
    word c0, c1, i;
    unsigned h0, h1;
    ghal_irq_source *src = NULL;

    irqs = 0;
    CHECK(ghal_irq_attach(GHAL_IRQ_HW(SB_IRQ), CountIrq, NULL, &src) ==
	  GHAL_OK);
    memset(&r, 0, sizeof(r));
    r.DR_bx = rate;
    r.DR_cx = channels;
    r.DR_dx = bits;
    CHECK(!Call(DRE_BSNWAV_SET_SAMPLING, &r));
    memset(&r, 0, sizeof(r));
    r.DR_cx = size;
    CHECK(!Call(DRE_BSNWAV_SECOND_ALLOC, &r));
    buf = r.DR_farPtr;
    CHECK(buf != NULL);
    CHECK(r.DR_cx == size && r.DR_dx == 0);
    if (!buf)
	return;
    for (i = 0; i < size; i++)
	buf[i] = (byte) (bits == 16 ? ((i / 4) % 2 ? 0x30 : 0xd0) :
			 ((i / 20) % 2 ? 0xc0 : 0x40));
    c0 = DmaCount(dmaCh);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_START_PLAY, &r));
    CHECK(r.DR_cx == 0);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_STATUS, &r));
    CHECK((byte) r.DR_cx == 4);			/* BSNW_PLAY_RUN */
    TimerSleep(35 * channels);
    c1 = DmaCount(dmaCh);
    /* stereo: the mixer's output register has its stereo bit */
    CHECK(((MixerReg(0x0e) & 2) != 0) == (channels == 2));
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_AI_STATE, &r));
    h0 = (byte) r.DR_cx;
    printf("newwave %u bits %u ch %u Hz: %u halves, %u interrupts, DMA %04x"
	   " -> %04x\n", bits, channels, rate, h0, irqs, c0, c1);
    CHECK(h0 >= 2);
    CHECK(irqs >= h0);
    CHECK(c0 != c1);
    /* the halves played were silenced (the caller did not keep them) */
    CHECK(buf[0] == (bits == 16 ? 0 : 0x80));
    /* paused: no more halves; continued: they go on */
    memset(&r, 0, sizeof(r));
    r.DR_cx = 1;
    CHECK(!Call(DRE_BSNWAV_SET_PAUSE, &r));
    CHECK((byte) (r.DR_cx >> 8) == 1);
    TimerSleep(5);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_AI_STATE, &r));
    h0 = (byte) r.DR_cx;
    TimerSleep(30 * channels);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_AI_STATE, &r));
    h1 = (byte) r.DR_cx;
    CHECK(h1 == h0);
    memset(&r, 0, sizeof(r));
    r.DR_cx = 0;
    CHECK(!Call(DRE_BSNWAV_SET_PAUSE, &r));
    CHECK((byte) (r.DR_cx >> 8) == 1);		/* the state asked */
    memset(&r, 0, sizeof(r));
    r.DR_cx = 2;
    CHECK(!Call(DRE_BSNWAV_SET_PAUSE, &r));
    CHECK((byte) (r.DR_cx >> 8) == 2);
    TimerSleep(35 * channels);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_AI_STATE, &r));
    h1 = (byte) r.DR_cx;
    CHECK(h1 > h0);
    /* the DAC is not free while NewWave plays */
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_STOP_REC_OR_PLAY, &r));
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_BSNWAV_GET_STATUS, &r));
    CHECK(r.DR_cx == 0);
    CHECK(!(MixerReg(0x0e) & 2));		/* stereo off again */
    if (src)
	(void) ghal_irq_detach(src);
}

int main(int argc, char **argv)
{
    const char *ini = "[sound]\r\nsynthDriver = bsd8st.geo\r\n";
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    MemHandle mh, mh2;
    word voices = 0;
    SupportedEnvelopeFormat fmt = 0;
    SoundDriverCapability cap = 0;

    const char *which;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (!getenv("BLASTER")) {
	printf("no BLASTER: not under dosrun with DOSRUN_SB16, skipped\n");
	return 0;
    }
    printf("BLASTER=%s\n", getenv("BLASTER"));
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash)
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "B8TOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/DMA", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/sound.geo", sound_geode, sound_geode_size);
    Put("SYSTEM/SOUND/bsd8st.geo", bsd8st_geode, bsd8st_geode_size);
    Put("SYSTEM/DMA/dosreal.geo", dosreal_geode, dosreal_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    snd = GeodeUseLibrary("sound.geo", 0, 0, &e);
    CHECK(snd != 0);
    drv = GeodeFind("bsd8st  ", GEODE_NAME_SIZE, 0, 0);
    CHECK(drv != 0);
    if (!snd || !drv) {
	printf("sound.geo or bsd8st.geo not loaded (%d)\n", (int) e);
	return 1;
    }
    dis = GeodeInfoDriver(drv);
    /* the board: the FM chip's voices, the DSP's DAC */
    S_SynthDriverInfo(&voices, &fmt, &cap);
    printf("synth: %u voices, format %u, capability %04x\n", voices, fmt,
	   cap);
    CHECK(voices == 9 && fmt == SEF_SBI_FORMAT);
    S_SampleDriverInfo(&voices, &cap);
    printf("sample: %u DACs, capability %04x\n", voices, cap);
    CHECK(voices == 1);
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DRE_SOUND_QUERY_DEVICE_CAPABILITY, &r));
    CHECK(r.DR_di == (SDDACC_DMA | SDDACC_INT));
    /* the rates of the DAC: 8-bit PCM of Geoworks 4000 - 23000 Hz, the
     * 8-bit mono of BestSound as well */
    memset(&r, 0, sizeof(r));
    r.DR_ax = MANUFACTURER_ID_GEOWORKS;
    r.DR_bx = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
    r.DR_dx = 44100;
    CHECK(!Call(DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT, &r));
    CHECK(r.DR_dx == 23000 && r.DR_cx == 8192);
    memset(&r, 0, sizeof(r));
    r.DR_ax = MANUFACTURER_ID_BSW;
    r.DR_bx = DACSF_8_BIT_MONO;
    r.DR_dx = 50000;
    CHECK(!Call(DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT, &r));
    CHECK(r.DR_dx == 23000);
    memset(&r, 0, sizeof(r));
    r.DR_ax = MANUFACTURER_ID_BSW;
    r.DR_bx = DACSF_8_BIT_MONO;
    r.DR_dx = 1000;
    CHECK(!Call(DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT, &r));
    CHECK(r.DR_dx == 4000);
    /* the formats of the SB16 are not the Pro's */
    memset(&r, 0, sizeof(r));
    r.DR_ax = MANUFACTURER_ID_BSW;
    r.DR_bx = DACSF_16_BIT_STEREO;
    r.DR_dx = 22050;
    CHECK(!Call(DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT, &r));
    CHECK(r.DR_dx == 0);

    /* notes on the FM chip */
    PlayNote(IP_FLUTE, 440, DYNAMIC_FF, 300, &mh);
    PlayNote(IP_ACOUSTIC_GRAND_PIANO, 262, DYNAMIC_F, 300, &mh2);
    TimerSleep(30);
    S_FreeMusicNote(mh);
    S_FreeMusicNote(mh2);

    /* the parts to run (argv[1], for finding a hang): s dac, m mixer, r
     * recording, n NewWave play; all by default */
    which = argc > 1 ? argv[1] : "smrn";
    if (strchr(which, 'a'))
	TestSampleStream(0);
    if (strchr(which, 'p'))
	TestSampleStream(8000);
    if (strchr(which, 's'))
	TestSampleStream(argc > 2 ? (unsigned) atoi(argv[2]) : 48000);
    if (strchr(which, 'm'))
	TestMixer();
    if (strchr(which, 'r')) {
	TestRms();
	TestRecord(8, 1, 22050, 0x4000, 1);
    }
    if (strchr(which, 'R'))
	TestRecord(8, 2, 11025, 0x4000, 1);
    if (strchr(which, 'n')) {
	TestNewWave(8, 1, 11025, 4096, 1);
	TestNewWave(8, 2, 11025, 16384, 1);
    }
    GeodeFreeLibrary(snd);
    printf("%s\n", fails ? "FAILED" : "bsd8st: ok");
    return fails != 0;
}
