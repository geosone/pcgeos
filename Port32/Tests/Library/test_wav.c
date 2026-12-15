/*
 * test_wav.c -- the wav library (Library/Wav) on the sound library with
 * the test driver tsnddrv (Port32/Tests/Geode/tsnddrv.c), whose DAC takes
 * 8-bit mono PCM; the test reads the DAC's stream as the hardware would
 * and compares it with what the format must give:
 *   - 8-bit PCM as it is, 16-bit PCM cut to its high bytes plus 80h,
 *     a rate above 22050 halved by dropping every other sample;
 *   - IMA ADPCM and Microsoft ADPCM in blocks that do not divide the
 *     buffer, with a short block at the end, against a decoder of the
 *     algorithm written the other way round; chunks before, between and
 *     after the format and data chunks;
 *   - what is no sound: not RIFF/WAVE, an AIFF file, three channels, a
 *     stereo file the driver cannot play, "sound = false" in [ui];
 *   - WavPlayFile (a thread of its own) and WavPlayInitSound (the key of
 *     the token in [sound]); the exclusive lock keeps the sound back.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <geosdriver.h>
#include <sound.h>
#include <Internal/soundDrv.h>
#include <Internal/strDrInt.h>
#include <heap.h>
#include <thread.h>
#include <timer.h>
#include <initfile.h>
#include "tsnddrv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char wav_geode[], sound_geode[], stream_geode[],
    tsnddrv_geode[];
extern const unsigned long wav_geode_size, sound_geode_size, stream_geode_size,
    tsnddrv_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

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

static GeodeHandle wav, strm;
static TsndLog *tlog;

/* the library's routines by entry number (wav32.gp) */
#define E(n, f)	((__typeof__(&f)) ProcGetLibraryEntry(wav, (n)))
extern void WavPlayFile(DiskHandle disk, const char *path, const char *fname);
extern void PlaySoundFromFile(FileHandle file);
extern void WavPlayInitSound(GeodeToken *geodeToken, word enumType);
extern void WavLockExclusive(void);
extern void WavUnlockExclusive(void);
#define W_PlayFile		E(0, WavPlayFile)
#define W_PlaySoundFromFile	E(1, PlaySoundFromFile)
#define W_PlayFileC		E(2, WavPlayFile)
#define W_PlaySoundFromFileC	E(3, PlaySoundFromFile)
#define W_PlayInitSound		E(4, WavPlayInitSound)
#define W_Lock			E(6, WavLockExclusive)
#define W_Unlock		E(7, WavUnlockExclusive)

/* --- the DAC: a thread reading its stream all the time */
#define GOT_MAX 24000
static byte got[GOT_MAX];
static volatile word gotN;
static volatile Boolean dacStop, dacRunning;

static word Dac(word v)
{
    byte b;

    (void) v;
    dacRunning = TRUE;
    while (!dacStop) {
	Boolean any = FALSE;
	StreamData *sd = tlog->TL_dacStream ?
	    StreamDataOf(tlog->TL_dacStream) : NULL;

	while (sd && !StreamGetByteNB(sd, &b)) {
	    if (gotN < GOT_MAX)
		got[gotN++] = b;
	    any = TRUE;
	}
	if (sd)				/* room: the library writes more */
	    ((__typeof__(&StreamWriteDataNotify))
	     ProcGetLibraryEntry(strm, 2))(sd);
	if (!any)
	    TimerSleep(1);
    }
    dacRunning = FALSE;
    return 0;
}

/* wait (up to 20 s) until n bytes arrived */
static Boolean WaitGot(word n)
{
    int t;

    for (t = 0; t < 1200; t++) {
	if (gotN >= n)
	    return TRUE;
	TimerSleep(1);
    }
    return FALSE;
}

/* --- the files */
static byte file[24000];
static unsigned flen;

static void P8(byte v)
{
    file[flen++] = v;
}

static void P16(word v)
{
    P8((byte) v);
    P8((byte) (v >> 8));
}

static void P32(dword v)
{
    P16((word) v);
    P16((word) (v >> 16));
}

static void PTag(const char *t)
{
    memcpy(file + flen, t, 4);
    flen += 4;
}

static void PBytes(const void *p, unsigned n)
{
    memcpy(file + flen, p, n);
    flen += n;
}

/* a RIFF/WAVE file: extra chunks, the format chunk of tag, channels, rate,
 * block align, bits and the extra data, the data chunk */
static void Wave(word tag, word ch, dword rate, word align, word bits,
		 const byte *extra, unsigned extraLen, const byte *data,
		 unsigned dataLen, Boolean chunks)
{
    flen = 0;
    PTag("RIFF");
    P32(0);					/* the size: not looked at */
    PTag("WAVE");
    if (chunks) {
	PTag("LIST");
	P32(6);
	PBytes("abcdef", 6);
    }
    PTag("fmt ");
    P32(16 + (extraLen ? 2 + extraLen : 0));
    P16(tag);
    P16(ch);
    P32(rate);
    P32(rate * ch * (bits / 8 ? bits / 8 : 1));
    P16(align);
    P16(bits);
    if (extraLen) {
	P16((word) extraLen);
	PBytes(extra, extraLen);
    }
    if (chunks) {
	PTag("fact");
	P32(4);
	P32(12345);
    }
    PTag("data");
    P32(dataLen);
    PBytes(data, dataLen);
    if (chunks) {
	PTag("junk");
	P32(2);
	P16(0);
    }
}

static FileHandle OpenWave(const char *name)
{
    FileHandle fh;

    Put(name, file, flen);
    fh = FileOpen(name + 7, FILE_DENY_W | FILE_ACCESS_R);	/* SYSTEM/ */
    CHECK(fh != 0);
    return fh;
}

/* play file in the thread of this test; what came out is got[0..gotN) */
static void Play(const char *name)
{
    FileHandle fh = OpenWave(name);

    gotN = 0;
    if (fh) {
	W_PlaySoundFromFile(fh);
	FileClose(fh, FALSE);
    }
    TimerSleep(2);
}

static unsigned rnd = 12345;

static byte Rnd(void)
{
    rnd = rnd * 1103515245u + 12345u;
    return (byte) (rnd >> 16);
}

/* --- the decoders of the test: the algorithms of the formats */
static const int imaStep[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37,
    41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
    190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
    18500, 20350, 22385, 24623, 27086, 29794, 32767
};
static const int imaAdj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static unsigned RefIma(const byte *src, unsigned n, unsigned align,
		       byte *out)
{
    unsigned o = 0;

    while (n >= 4) {
	unsigned len = n < align ? n : align, i;
	int pred = (short) (src[0] | src[1] << 8), idx = src[2];

	n -= len;
	out[o++] = (byte) ((pred >> 8) + 128);
	for (i = 4; i < len; i++) {
	    int h;

	    for (h = 0; h < 2; h++) {
		int nib = h ? src[i] >> 4 : src[i] & 15;
		int step = imaStep[idx];
		int diff = step >> 3;

		if (nib & 1)
		    diff += step >> 2;
		if (nib & 2)
		    diff += step >> 1;
		if (nib & 4)
		    diff += step;
		pred += (nib & 8) ? -diff : diff;
		if (pred > 32767)
		    pred = 32767;
		if (pred < -32768)
		    pred = -32768;
		idx += imaAdj[nib & 7];
		if (idx < 0)
		    idx = 0;
		if (idx > 88)
		    idx = 88;
		out[o++] = (byte) ((pred >> 8) + 128);
	    }
	}
	src += len;
    }
    return o;
}

static const int msAdapt[16] = {
    230, 230, 230, 230, 307, 409, 512, 614,
    768, 614, 512, 409, 307, 230, 230, 230
};
static const short msCoef[7][2] = {
    { 256, 0 }, { 512, -256 }, { 0, 0 }, { 192, 64 }, { 240, 0 },
    { 460, -208 }, { 392, -232 }
};

static unsigned RefMs(const byte *src, unsigned n, unsigned align,
		      unsigned spb, byte *out)
{
    unsigned o = 0;

    while (n >= 7) {
	unsigned len = n < align ? n : align, i, count, c = 0;
	int pred = src[0];
	int delta = (short) (src[1] | src[2] << 8);
	int s1 = (short) (src[3] | src[4] << 8);
	int s2 = (short) (src[5] | src[6] << 8);

	n -= len;
	out[o++] = (byte) ((s2 >> 8) + 128);
	out[o++] = (byte) ((s1 >> 8) + 128);
	count = (len - 7) * 2;
	if (spb - 2 < count)
	    count = spb - 2;
	for (i = 7; c < count; i++) {
	    int h;

	    for (h = 0; h < 2 && c < count; h++, c++) {
		int nib = h ? src[i] & 15 : src[i] >> 4;
		int sn = nib >= 8 ? nib - 16 : nib;
		int p = (s1 * msCoef[pred][0] + s2 * msCoef[pred][1]) >> 8;
		int s = p + delta * sn;

		if (s > 32767)
		    s = 32767;
		if (s < -32768)
		    s = -32768;
		s2 = s1;
		s1 = s;
		delta = (msAdapt[nib] * delta) >> 8;
		if (delta < 16)
		    delta = 16;
		out[o++] = (byte) ((s >> 8) + 128);
	    }
	}
	src += len;
    }
    return o;
}

/* --- the tests */
static byte pcm[GOT_MAX], want[GOT_MAX];

static void Pcm(void)
{
    unsigned i;
    word s;

    /* 8 bits, as they are; chunks around */
    for (i = 0; i < 1500; i++)
	pcm[i] = (byte) (i * 7 + 3);
    Wave(1, 1, 8000, 1, 8, NULL, 0, pcm, 1500, TRUE);
    Play("SYSTEM/p8.wav");
    CHECK(gotN == 1500 && !memcmp(got, pcm, 1500));
    /* through the entry of the C name too */
    {
	FileHandle fh = OpenWave("SYSTEM/p8.wav");

	gotN = 0;
	W_PlaySoundFromFileC(fh);
	FileClose(fh, FALSE);
	TimerSleep(2);
	CHECK(gotN == 1500 && !memcmp(got, pcm, 1500));
    }

    /* 16 bits: the high bytes plus 80h; more than one buffer */
    for (i = 0; i < 5000; i++) {
	s = (word) (i * 37 - 90000);
	pcm[2 * i] = (byte) s;
	pcm[2 * i + 1] = (byte) (s >> 8);
	want[i] = (byte) ((s >> 8) + 0x80);
    }
    Wave(1, 1, 8000, 2, 16, NULL, 0, pcm, 10000, FALSE);
    Play("SYSTEM/p16.wav");
    CHECK(gotN == 5000 && !memcmp(got, want, 5000));

    /* 44100 Hz: half the rate, every other sample */
    for (i = 0; i < 6000; i++) {
	s = (word) (i * 11);
	pcm[2 * i] = (byte) s;
	pcm[2 * i + 1] = (byte) (s >> 8);
    }
    for (i = 0; i < 3000; i++)
	want[i] = (byte) (((i * 2 * 11) >> 8) + 0x80);
    Wave(1, 1, 44100, 2, 16, NULL, 0, pcm, 12000, FALSE);
    Play("SYSTEM/p44.wav");
    CHECK(gotN == 3000 && !memcmp(got, want, 3000));
    /* the rate the DAC was told */
    {
	int j, n = 0;

	for (j = 0; j < tlog->TL_count; j++)
	    if (tlog->TL_ev[j].TE_fn == DRE_SOUND_DAC_SET_SAMPLE_RATE_AND_FORMAT)
		n++;
	CHECK(n >= 4);
    }
    /* 8 bits at 44100: every other byte */
    for (i = 0; i < 4000; i++)
	pcm[i] = (byte) (i * 5);
    for (i = 0; i < 2000; i++)
	want[i] = pcm[i * 2];
    Wave(1, 1, 44100, 1, 8, NULL, 0, pcm, 4000, FALSE);
    Play("SYSTEM/p44b.wav");
    CHECK(gotN == 2000 && !memcmp(got, want, 2000));

    /* the data chunk longer than the file: what there is is played */
    for (i = 0; i < 300; i++)
	pcm[i] = (byte) (i + 1);
    Wave(1, 1, 8000, 1, 8, NULL, 0, pcm, 300, FALSE);
    flen -= 100;
    Play("SYSTEM/short.wav");
    CHECK(gotN == 200 && !memcmp(got, pcm, 200));
}

static void Ima(void)
{
    byte extra[2], data[200 * 45 + 100];
    unsigned i, n = 200 * 45 + 100, o;
    word spb = (200 - 4) * 2 + 1;

    for (i = 0; i < n; i++)
	data[i] = Rnd();
    for (i = 0; i < n; i += 200) {	/* the headers: pred, index */
	data[i + 2] = (byte) (Rnd() % 89);
	data[i + 3] = 0;
    }
    extra[0] = (byte) spb;
    extra[1] = (byte) (spb >> 8);
    o = RefIma(data, n, 200, want);
    Wave(0x11, 1, 8000, 200, 4, extra, 2, data, n, TRUE);
    Play("SYSTEM/ima.wav");
    CHECK(o > 8000 && gotN == o && !memcmp(got, want, o));
    if (gotN != o)
	printf("ima: %u bytes, want %u\n", (unsigned) gotN, o);
    for (i = 0; i < o && i < gotN; i++)
	if (got[i] != want[i]) {
	    printf("ima: first difference at %u: %u, want %u\n", i, got[i], want[i]);
	    break;
	}
    /* stereo IMA is not played */
    Wave(0x11, 2, 8000, 200, 4, extra, 2, data, 400, FALSE);
    Play("SYSTEM/imast.wav");
    CHECK(gotN == 0);
}

static void Ms(void)
{
    byte extra[4 + 28], data[200 * 45 + 100];
    unsigned i, n = 200 * 45 + 100, o;
    word spb = (200 - 7) * 2 + 2;

    extra[0] = (byte) spb;
    extra[1] = (byte) (spb >> 8);
    extra[2] = 7;
    extra[3] = 0;
    for (i = 0; i < 7; i++) {
	extra[4 + i * 4] = (byte) msCoef[i][0];
	extra[5 + i * 4] = (byte) (msCoef[i][0] >> 8);
	extra[6 + i * 4] = (byte) msCoef[i][1];
	extra[7 + i * 4] = (byte) (msCoef[i][1] >> 8);
    }
    /* small errors: the step (a 16-bit number, as in the asm) stays in
     * its range; full-scale noise would not */
    for (i = 0; i < n; i++) {
	static const byte nib[9] = { 12, 13, 14, 15, 0, 1, 2, 3, 4 };

	data[i] = (byte) (nib[Rnd() % 9] << 4 | nib[Rnd() % 9]);
    }
    for (i = 0; i < n; i += 200) {	/* the headers */
	word delta = (word) (16 + Rnd() % 200);
	short s1 = (short) ((Rnd() << 8 | Rnd()) % 4000 - 2000);
	short s2 = (short) ((Rnd() << 8 | Rnd()) % 4000 - 2000);

	data[i] = (byte) (Rnd() % 7);
	data[i + 1] = (byte) delta;
	data[i + 2] = (byte) (delta >> 8);
	data[i + 3] = (byte) s1;
	data[i + 4] = (byte) (s1 >> 8);
	data[i + 5] = (byte) s2;
	data[i + 6] = (byte) (s2 >> 8);
    }
    o = RefMs(data, n, 200, spb, want);
    Wave(2, 1, 8000, 200, 4, extra, sizeof(extra), data, n,
	 TRUE);
    Play("SYSTEM/ms.wav");
    CHECK(o > 8000 && gotN == o && !memcmp(got, want, o));
    if (gotN != o)
	printf("ms: %u bytes, want %u\n", (unsigned) gotN, o);
    for (i = 0; i < o && i < gotN; i++)
	if (got[i] != want[i]) {
	    printf("ms: first difference at %u: %u, want %u\n", i, got[i], want[i]);
	    break;
	}
    /* the coefficient sets are fewer than the extra data says: no sound */
    extra[2] = 9;
    Wave(2, 1, 8000, 200, 4, extra, sizeof(extra), data, 400,
	 FALSE);
    Play("SYSTEM/msbad.wav");
    CHECK(gotN == 0);
}

static void NoSound(void)
{
    byte d[400];
    FileHandle fh;

    memset(d, 0x55, sizeof(d));
    /* not a RIFF file */
    memset(file, 'x', 200);
    flen = 200;
    Play("SYSTEM/junk.wav");
    CHECK(gotN == 0);
    /* an AIFF file is known and not played */
    flen = 0;
    PTag("FORM");
    P32(0);
    PTag("AIFF");
    PBytes(d, 100);
    Play("SYSTEM/a.aif");
    CHECK(gotN == 0);
    /* three channels, 12 bits, a format of another tag */
    Wave(1, 3, 8000, 1, 8, NULL, 0, d, 400, FALSE);
    Play("SYSTEM/ch3.wav");
    CHECK(gotN == 0);
    Wave(1, 1, 8000, 2, 12, NULL, 0, d, 400, FALSE);
    Play("SYSTEM/b12.wav");
    CHECK(gotN == 0);
    Wave(0x55, 1, 8000, 1, 8, NULL, 0, d, 400, FALSE);
    Play("SYSTEM/tag.wav");
    CHECK(gotN == 0);
    /* no data chunk */
    Wave(1, 1, 8000, 1, 8, NULL, 0, d, 0, FALSE);
    flen -= 8;
    Play("SYSTEM/nodata.wav");
    CHECK(gotN == 0);
    /* stereo: the DAC of the test cannot */
    Wave(1, 2, 8000, 2, 8, NULL, 0, d, 400, FALSE);
    Play("SYSTEM/st.wav");
    CHECK(gotN == 0);
    /* and the DAC is free for the next sound */
    Wave(1, 1, 8000, 1, 8, NULL, 0, d, 400, FALSE);
    Play("SYSTEM/ok.wav");
    CHECK(gotN == 400 && !memcmp(got, d, 400));

    /* "sound = false" in [ui] */
    InitFileWriteBoolean("ui", "sound", FALSE);
    fh = OpenWave("SYSTEM/ok.wav");
    gotN = 0;
    if (fh) {
	W_PlaySoundFromFile(fh);
	FileClose(fh, FALSE);
    }
    TimerSleep(5);
    CHECK(gotN == 0);
    InitFileWriteBoolean("ui", "sound", TRUE);
}

static void Threads(void)
{
    byte d[600];
    GeodeToken tok;
    unsigned i;

    for (i = 0; i < 600; i++)
	d[i] = (byte) (i * 3);
    Wave(1, 1, 8000, 1, 8, NULL, 0, d, 600, FALSE);
    Put("SYSTEM/thr.wav", file, flen);

    /* WavPlayFile: a thread of its own, the path of a standard path */
    gotN = 0;
    W_PlayFile(SP_SYSTEM, ".", "thr.wav");
    CHECK(WaitGot(600) && !memcmp(got, d, 600));
    W_Lock();				/* waits for the end */
    W_Unlock();
    TimerSleep(2);
    CHECK(gotN == 600);

    /* the exclusive lock keeps the sound back */
    gotN = 0;
    W_Lock();
    W_PlayFileC(SP_SYSTEM, ".", "thr.wav");
    TimerSleep(30);
    CHECK(gotN == 0);
    W_Unlock();
    CHECK(WaitGot(600) && !memcmp(got, d, 600));
    W_Lock();
    W_Unlock();

    /* a file that is not there: nothing, and no harm */
    gotN = 0;
    W_PlayFile(SP_SYSTEM, ".", "nonesuch.wav");
    TimerSleep(10);
    CHECK(gotN == 0);

    /* WavPlayInitSound: [sound] 84_69_83_84_0_3 = tone.wav, in "sounds"
     * of the private data */
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/sounds", NULL, 0);
    Put("PRIVDATA/sounds/tone.wav", file, flen);
    InitFileWriteString("sound", "84_69_83_84_0_3", "tone.wav");
    memcpy(tok.GT_chars, "TEST", 4);
    tok.GT_manufID = 0;
    gotN = 0;
    W_PlayInitSound(&tok, 3);
    CHECK(WaitGot(600) && !memcmp(got, d, 600));
    W_Lock();
    W_Unlock();
    /* a key that is not there */
    gotN = 0;
    W_PlayInitSound(&tok, 4);
    TimerSleep(10);
    CHECK(gotN == 0);
}

int main(int argc, char **argv)
{
    const char *ini = "[sound]\r\nsynthDriver = tsnddrv.geo\r\n"
		      "[ui]\r\nsound = true\r\n";
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    DriverRegs r;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GWAVTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/sound.geo", sound_geode, sound_geode_size);
    Put("SYSTEM/wav.geo", wav_geode, wav_geode_size);
    Put("SYSTEM/SOUND/tsnddrv.geo", tsnddrv_geode, tsnddrv_geode_size);
    Put("geos.ini", ini, strlen(ini));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    wav = GeodeUseLibrary("wav.geo", 0, 0, &e);
    CHECK(wav != 0);
    if (!wav) {
	printf("wav.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    strm = GeodeFind("stream  ", GEODE_NAME_SIZE, 0, 0);
    CHECK(strm != 0);
    drv = GeodeFind("tsnddrv ", GEODE_NAME_SIZE, 0, 0);
    CHECK(drv != 0);
    if (!drv || !strm)
	return 1;
    memset(&r, 0, sizeof(r));
    CHECK(!DriverCall(GeodeInfoDriver(drv), TSND_GET_LOG, &r));
    tlog = r.DR_farPtr;

    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, Dac, 2048,
		       GeodeGetProcessHandle()) != 0);
    Pcm();
    Ima();
    Ms();
    NoSound();
    Threads();

    dacStop = TRUE;
    while (dacRunning)
	TimerSleep(1);
    printf("%d driver calls\n", (int) tlog->TL_count);
    GeodeFreeLibrary(wav);
    printf("%s\n", fails ? "FAILED" : "wav: ok");
    return fails != 0;
}
