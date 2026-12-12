/*
 * test_sblaster.c -- the PC's sound drivers of dos32 on the hardware
 * (ctest under Port32/tools/dosrun.sh with DOSRUN_SB16: QEMU's Sound
 * Blaster 16 at 220h, IRQ 5, DMA 1, and its OPL2, both to an audio
 * backend of none; the PC speaker has no backend either: nothing is
 * heard):
 *   - the Sound Blaster driver (Driver/Sound/SoundBlaster) under the
 *     sound library, with the DMA driver (Driver/DMA/DOSReal): the DSP
 *     found (one DAC) and the FM chip (9 voices); notes played;
 *   - a sample stream through the DAC: 8-bit PCM at 8000 Hz, two
 *     seconds, more than the stream holds: played at its rate, a block
 *     per tick (the board's interrupts, counted beside the driver's
 *     handler), the 8237's channel 1 reading;
 *   - the standard driver (Driver/Sound/Standard): the PC speaker's
 *     timer 2 and gate for a note, off after it.
 */
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <sound.h>
#include <Internal/soundDrv.h>
#include <heap.h>
#include <thread.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char sound_geode[], stream_geode[], sblaster_geode[],
    standard_geode[], dosreal_geode[];
extern const unsigned long sound_geode_size, stream_geode_size,
    sblaster_geode_size, standard_geode_size, dosreal_geode_size;

#define SB_IRQ		5

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';
static GeodeHandle snd;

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

static void CountIrq(void *ctx)
{
    uint64_t now = ghal_time_monotonic_ns();

    (void) ctx;
    if (!irqs++)
	firstIrq = now;
    lastIrq = now;
}

/* the 8237's current count of channel 1 */
static word Dma1Count(void)
{
    word c;

    ghal_crit_enter();
    ghal_io_out8(0x0c, 0);			/* the flip-flop */
    c = ghal_io_in8(0x03);
    c = (word) (c | ghal_io_in8(0x03) << 8);
    ghal_crit_leave();
    return c;
}

/* timer 2's count, latched */
static word Timer2(void)
{
    word c;

    ghal_crit_enter();
    ghal_io_out8(0x43, 0x80);
    c = ghal_io_in8(0x42);
    c = (word) (c | ghal_io_in8(0x42) << 8);
    ghal_crit_leave();
    return c;
}

static void PlayNote(InstrumentPatch inst, word freq, word vol, word ms,
		     MemHandle *mh)
{
    CHECK(S_AllocMusicNote(inst, IT_STANDARD_TABLE, freq, vol,
			      SSDTT_MSEC, ms, mh) == SOUND_ERROR_NO_ERRORS);
    CHECK(S_PlayMusicNote(*mh, SP_STANDARD, 1, UNLOCK_ON_EOS) ==
	  SOUND_ERROR_NO_ERRORS);
}

static void TestSampleStream(void)
{
    static byte sq[16000];
    SampleFormatDescription d;
    MemHandle mh;
    ghal_irq_source *src = NULL;
    uint64_t t0, t1;
    word c0, c1;
    size_t i;
    double played;

    for (i = 0; i < sizeof(sq); i++)
	sq[i] = (byte) ((i / 20) % 2 ? 0x80 + 64 : 0x80 - 64);
    CHECK(ghal_irq_attach(GHAL_IRQ_HW(SB_IRQ), CountIrq, NULL, &src) ==
	  GHAL_OK);
    CHECK(S_AllocSampleStream(&mh) == 0);
    CHECK(S_EnableSampleStream(mh, SP_STANDARD, 8000, 0,
				  DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET) == 0);
    d.SFD_manufact = 0;
    d.SFD_format = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
    d.SFD_rate = 8000;
    d.SFD_playFlags = DACPF_CATENATE;
    c0 = Dma1Count();
    t0 = ghal_time_monotonic_ns();
    /* more than the stream holds (8K): returns once the DAC took the
     * rest */
    CHECK(S_PlayToSampleStream(mh, (const word *) sq, sizeof(sq), &d) == 0);
    t1 = ghal_time_monotonic_ns();
    TimerSleep(10);
    c1 = Dma1Count();
    printf("dac: written in %u ms, DMA count %04x -> %04x\n",
	   (unsigned) ((t1 - t0) / 1000000), c0, c1);
    CHECK(c0 != c1);			/* the 8237 reads */
    TimerSleep(90);			/* the rest played (1 s) */
    played = irqs ? (double) (lastIrq - firstIrq) / 1e9 : 0;
    printf("dac: %u interrupts in %.2f s\n", irqs, played);
    /* 8000 / 60 = 133 bytes a block: 120 blocks in two seconds */
    CHECK(irqs >= 110 && irqs <= 130);
    CHECK(played > 1.7 && played < 2.4);
    /* writing took the time of the second half */
    CHECK(t1 - t0 > 700000000ull && t1 - t0 < 1600000000ull);
    S_DisableSampleStream(mh);
    S_FreeSampleStream(mh);
    if (src)
	(void) ghal_irq_detach(src);
}

static void TestSpeaker(void)
{
    GeodeLoadError e;
    GeodeHandle gh;
    DriverInfoStruct *dis;
    DriverRegs r;
    word a, b;

    FilePushDir();
    CHECK(FileSetCurrentPath(SP_SYSTEM, "SOUND") != 0);
    gh = GeodeUseDriver("standard.geo", SOUND_PROTO_MAJOR,
			SOUND_PROTO_MINOR, &e);
    FilePopDir();
    CHECK(gh != 0);
    if (!gh)
	return;
    dis = GeodeInfoDriver(gh);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_SOUND_QUERY_DEVICE_CAPABILITY, &r));
    CHECK(r.DR_ax == 1 && r.DR_dx == 0 && r.DR_bx == SEF_NO_FORMAT);
    /* off after the initialization */
    CHECK((ghal_io_in8(0x61) & 3) == 0);
    /* voice 1, too low a note, no volume: nothing */
    memset(&r, 0, sizeof(r));
    r.DR_ax = 440; r.DR_bx = 0xffff; r.DR_cx = 1;
    (void) DriverCall(dis, DRE_SOUND_VOICE_ON, &r);
    r.DR_ax = 18; r.DR_cx = 0;
    (void) DriverCall(dis, DRE_SOUND_VOICE_ON, &r);
    r.DR_ax = 440; r.DR_bx = 0;
    (void) DriverCall(dis, DRE_SOUND_VOICE_ON, &r);
    CHECK((ghal_io_in8(0x61) & 3) == 0);
    /* an A: timer 2 counts 1193180 / 440 = 2711, gate and speaker on */
    r.DR_ax = 440; r.DR_bx = 0xffff; r.DR_cx = 0;
    CHECK(!DriverCall(dis, DRE_SOUND_VOICE_ON, &r));
    CHECK((ghal_io_in8(0x61) & 3) == 3);
    a = Timer2();
    b = Timer2();
    printf("speaker: timer 2 %u, %u\n", a, b);
    CHECK(a <= 2711 && b <= 2711 && a != b);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(dis, DRE_SOUND_VOICE_OFF, &r));
    CHECK((ghal_io_in8(0x61) & 3) == 0);
    /* no DAC */
    CHECK(DriverCall(dis, DRE_SOUND_DAC_ATTACH_TO_STREAM, &r));
    GeodeFreeDriver(gh);
}

int main(int argc, char **argv)
{
    const char *ini = "[sound]\r\nsynthDriver = sblaster.geo\r\n";
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;
    MemHandle mh, mh2;
    word voices = 0;
    SupportedEnvelopeFormat fmt = 0;
    SoundDriverCapability cap = 0;

    (void) argc;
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
    strcat(top, "SBTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/DMA", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/sound.geo", sound_geode, sound_geode_size);
    Put("SYSTEM/SOUND/sblaster.geo", sblaster_geode, sblaster_geode_size);
    Put("SYSTEM/SOUND/standard.geo", standard_geode, standard_geode_size);
    Put("SYSTEM/DMA/dosreal.geo", dosreal_geode, dosreal_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    snd = GeodeUseLibrary("sound.geo", 0, 0, &e);
    CHECK(snd != 0);
    drv = GeodeFind("sblaster", GEODE_NAME_SIZE, 0, 0);
    CHECK(drv != 0);
    if (!snd || !drv) {
	printf("sound.geo or sblaster.geo not loaded (%d)\n", (int) e);
	return 1;
    }
    /* the board: the FM chip's voices, the DSP's DAC */
    S_SynthDriverInfo(&voices, &fmt, &cap);
    printf("synth: %u voices, format %u, capability %04x\n", voices, fmt,
	   cap);
    CHECK(voices == 9 && fmt == SEF_SBI_FORMAT);
    S_SampleDriverInfo(&voices, &cap);
    printf("sample: %u DACs, capability %04x\n", voices, cap);
    CHECK(voices == 1);
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(GeodeInfoDriver(drv),
		      DRE_SOUND_QUERY_DEVICE_CAPABILITY, &r));
    CHECK(r.DR_di == (SDDACC_DMA | SDDACC_INT));
    /* the rates of the DAC: 8-bit PCM of Geoworks, 4000 - 23000 Hz */
    memset(&r, 0, sizeof(r));
    r.DR_ax = MANUFACTURER_ID_GEOWORKS;
    r.DR_bx = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
    r.DR_dx = 44100;
    (void) DriverCall(GeodeInfoDriver(drv),
		      DRE_SOUND_DAC_CHECK_SAMPLE_RATE_AND_FORMAT, &r);
    CHECK(r.DR_dx == 23000 && r.DR_cx == 8192);

    /* notes on the FM chip */
    PlayNote(IP_FLUTE, 440, DYNAMIC_FF, 300, &mh);
    PlayNote(IP_ACOUSTIC_GRAND_PIANO, 262, DYNAMIC_F, 300, &mh2);
    TimerSleep(30);
    S_FreeMusicNote(mh);
    S_FreeMusicNote(mh2);

    TestSampleStream();
    TestSpeaker();
    GeodeFreeLibrary(snd);
    printf("%s\n", fails ? "FAILED" : "sblaster: ok");
    return fails != 0;
}
