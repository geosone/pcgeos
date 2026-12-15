/*
 * wav.c -- the wav library in C (Port32; after wav.asm): plays RIFF/WAVE
 * files through a sample stream of the sound library.
 *
 *   WavPlayFile(disk, path, fname)   plays a file in a thread of its own
 *   PlaySoundFromFile(file)          plays an open file, here
 *   WavPlayInitSound(token, n)       plays the file the [sound] key of
 *                                    the token and n names
 *   WavLockExclusive/Unlock          one sound at a time; others may wait
 *                                    for it to end
 *
 * Formats: PCM of 8 or 16 bits, mono or stereo (16 bits cut to 8, a rate
 * above 22050 halved by dropping every other sample), IMA ADPCM and
 * Microsoft ADPCM (mono, 4 bits; adpcm.c).  An AIFF file is recognized
 * and not played, as in the asm (the BestSound library of the NDO2000
 * build is not in the port).
 */
#include "wavLocal.h"
#include <string.h>

/* the global exclusive: only one thread plays at a time */
static Semaphore wavSem = { 1, 0 };

void WavLockExclusive(void)
{
    (void) KSemP(&wavSem, SEM_FOREVER);
}

void WavUnlockExclusive(void)
{
    KSemV(&wavSem);
}

/* WavFilePathBlock: what the thread plays */
typedef struct {
    word	WFPB_disk;		/* a disk or a StandardPath */
    PathName	WFPB_path;
    FileLongName WFPB_file;
} WavFilePathBlock;

static word LE16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static dword LE32(const byte *p)
{
    return (dword) p[0] | ((dword) p[1] << 8) | ((dword) p[2] << 16) |
	   ((dword) p[3] << 24);
}

static Boolean ReadN(FileHandle fh, void *buf, word n)
{
    return FileRead(fh, buf, n, FALSE) != n;
}

/*
 * ReadDataFromFile: read up to max bytes of the data into p, no more than
 * there are left in the chunk.
 */
Boolean WavReadDataFromFile(WavPlay *wp, byte *p, word max, word *got)
{
    word n = max, r;

    if (wp->fileInfo.FFD_bytesLeft < n)
	n = (word) wp->fileInfo.FFD_bytesLeft;
    r = FileRead(wp->fileHandle, p, n, FALSE);
    *got = r;
    if (r != n) {
	if (ThreadGetError() != ERROR_SHORT_READ_WRITE)
	    return TRUE;
	/* an unexpected end of the file, perhaps the size was wrong:
	 * play what we have */
	wp->fileInfo.FFD_bytesLeft = 0;
	return FALSE;
    }
    wp->fileInfo.FFD_bytesLeft -= r;
    return FALSE;
}

/*
 * PlaySoundFromBuffer: play the sound that is in the buffer.
 */
Boolean WavPlayFromBuffer(WavPlay *wp, const byte *buf, word n)
{
    SampleFormatDescription d;

    d.SFD_manufact = wp->fileInfo.FFD_formatMID;
    d.SFD_format = wp->fileInfo.FFD_format;
    d.SFD_rate = wp->fileInfo.FFD_sampleRate;
    d.SFD_playFlags = DACPF_CATENATE;
    return SoundPlayToSampleStream(wp->dacHandle, (const word *) buf, n,
				   &d) != 0;
}

/*
 * PlaySoundPCM: the sound library plays this kind of data as it is, but
 * for the conversions: 16 to 8 bits (skip the low, earlier bytes; 16-bit
 * samples are signed and center on 0000h, 8-bit samples are unsigned and
 * center on 80h) and the undersampling (every other sample skipped).
 */
static void PlaySoundPCM(WavPlay *wp)
{
    MemHandle h = MemAlloc(DATA_BUFFER_SIZE, HF_FIXED, 0);
    byte *buf;

    if (!h)
	return;
    buf = (byte *) MemDeref(h);
    for (;;) {
	word n, i;

	if (WavReadDataFromFile(wp, buf, DATA_BUFFER_SIZE, &n))
	    break;
	if (wp->fileInfo.FFD_flags & FFF_16_TO_8_BITS) {
	    n = (word) (n / 2);
	    for (i = 0; i < n; i++)
		buf[i] = (byte) (buf[i * 2 + 1] + 0x80);
	}
	if (wp->fileInfo.FFD_flags & FFF_UNDERSAMPLE) {
	    if (wp->fileInfo.FFD_format & (DACSF_STEREO << SMID_FORMAT_OFFSET)) {
		/* stereo: of each two frames keep the first */
		word o = 0;

		for (i = 0; i + 3 < n; i += 4) {
		    buf[o++] = buf[i];
		    buf[o++] = buf[i + 1];
		}
		n = o;
	    } else {
		/* mono: of each two bytes keep the first */
		word o = 0;

		for (i = 0; i + 1 < n; i += 2)
		    buf[o++] = buf[i];
		n = o;
	    }
	}
	if (n && WavPlayFromBuffer(wp, buf, n))
	    break;
	if (wp->fileInfo.FFD_bytesLeft == 0)
	    break;
    }
    MemFree(h);
}

/*
 * PlaySound: plays the sound of the file we've processed, at a priority
 * as important as the sound is to the user.
 */
static void PlaySound(WavPlay *wp)
{
    ThreadModify(0, PRIORITY_TIME_CRITICAL, TMF_BASE_PRIO | TMF_ZERO_USAGE);
    switch (wp->fmtChunkInfo.FCD_formatTag) {
    case WAVE_FORMAT_PCM:
	PlaySoundPCM(wp);
	break;
    case WAVE_FORMAT_IMA_ADPCM:
	PlaySoundIMAADPCM(wp);
	break;
    case WAVE_FORMAT_ADPCM:
	PlaySoundMSADPCM(wp);
	break;
    }
}

/*
 * FindRIFFChunk: find the chunk of the ID in the file, after the current
 * position (which is then at the end of the chunk's ID); TRUE if there is
 * none.
 */
static Boolean FindRIFFChunk(FileHandle fh, const char *id)
{
    for (;;) {
	byte buf[4];

	if (ReadN(fh, buf, ID_STRING_LENGTH))
	    return TRUE;
	if (!memcmp(buf, id, 4))
	    return FALSE;
	/* skip the chunk */
	if (ReadN(fh, buf, 4))
	    return TRUE;
	FilePos(fh, LE32(buf), FILE_POS_RELATIVE);
    }
}

/*
 * ProcessRIFFFormatChunkEx: the extra data of the format chunk; TRUE if
 * there is none or on an error.
 */
static Boolean ProcessRIFFFormatChunkEx(WavPlay *wp)
{
    byte b[2];
    word left;
    MemHandle h;

    left = (word) (wp->chunkSize - wp->chunkRead);
    if (!left)
	return TRUE;
    if (ReadN(wp->fileHandle, b, 2))
	return TRUE;
    wp->extraSize = LE16(b);
    wp->chunkRead += 2;
    if ((word) (wp->chunkSize - wp->chunkRead) < wp->extraSize)
	return TRUE;
    h = MemAlloc(wp->extraSize ? wp->extraSize : 1, HF_FIXED, 0);
    if (!h)
	return TRUE;
    wp->extraHan = h;
    if (ReadN(wp->fileHandle, MemDeref(h), wp->extraSize))
	return TRUE;
    wp->chunkRead += wp->extraSize;
    return FALSE;
}

/*
 * ProcessRIFFFormatChunk: the format and the sample rate from the format
 * chunk, and the DACSampleFormat; TRUE if the format is not acceptable.
 */
static Boolean ProcessRIFFFormatChunk(WavPlay *wp)
{
    byte b[FCD_SIZE];
    FormatChunkDescriptor *f = &wp->fmtChunkInfo;
    word rate;
    dword skip;

    if (ReadN(wp->fileHandle, b, 4))
	return TRUE;
    wp->chunkSize = LE32(b);
    wp->chunkRead = FileRead(wp->fileHandle, b, FCD_SIZE, FALSE);
    if (wp->chunkRead != FCD_SIZE)
	return TRUE;
    f->FCD_formatTag = LE16(b);
    f->FCD_numChannels = LE16(b + 2);
    f->FCD_samplesPerSec = LE32(b + 4);
    f->FCD_avgBytesPerSec = LE32(b + 8);
    f->FCD_blockAlign = LE16(b + 12);
    f->FCD_bitsPerSample = LE16(b + 14);

    if (f->FCD_numChannels != MONO && f->FCD_numChannels != STEREO)
	return TRUE;
    rate = (word) f->FCD_samplesPerSec;
    /* to play 44.1 KHz on a sound driver that cannot: every other
     * sample, half the rate (PCM only) */
    if (rate > 22050 && f->FCD_formatTag == WAVE_FORMAT_PCM) {
	rate >>= 1;
	wp->fileInfo.FFD_flags |= FFF_UNDERSAMPLE;
    }
    wp->fileInfo.FFD_sampleRate = rate;
    wp->fileInfo.FFD_blockAlign = f->FCD_blockAlign;

    if (f->FCD_formatTag == WAVE_FORMAT_PCM) {
	if (f->FCD_bitsPerSample == 16)
	    wp->fileInfo.FFD_flags |= FFF_16_TO_8_BITS;
	else if (f->FCD_bitsPerSample != 8)
	    return TRUE;
	wp->fileInfo.FFD_format = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
	wp->fileInfo.FFD_formatMID = MANUFACTURER_ID_GEOWORKS;
	if (f->FCD_numChannels == STEREO)
	    wp->fileInfo.FFD_format |= DACSF_STEREO;
    } else if (f->FCD_formatTag == WAVE_FORMAT_IMA_ADPCM) {
	if (f->FCD_bitsPerSample != 4 || f->FCD_numChannels != MONO)
	    return TRUE;
	wp->fileInfo.FFD_format = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
	wp->fileInfo.FFD_formatMID = MANUFACTURER_ID_GEOWORKS;
    } else if (f->FCD_formatTag == WAVE_FORMAT_ADPCM) {
	word numCoeff;
	const byte *x;

	if (f->FCD_bitsPerSample != 4 || f->FCD_numChannels != MONO)
	    return TRUE;
	wp->fileInfo.FFD_format = DACSF_8_BIT_PCM << SMID_FORMAT_OFFSET;
	wp->fileInfo.FFD_formatMID = MANUFACTURER_ID_GEOWORKS;
	if (ProcessRIFFFormatChunkEx(wp))
	    return TRUE;
	if (wp->extraSize < MSAWF_HEADER_SIZE)
	    return TRUE;		/* missing the base fields */
	x = (const byte *) MemDeref(wp->extraHan);
	numCoeff = LE16(x + 2);
	if ((word) (wp->extraSize - MSAWF_HEADER_SIZE) < numCoeff * 4)
	    return TRUE;		/* coeff set too small */
    } else
	return TRUE;

    /* the file position to the end of the format chunk */
    skip = wp->chunkSize - wp->chunkRead;
    if (skip)
	FilePos(wp->fileHandle, skip, FILE_POS_RELATIVE);
    return FALSE;
}

/*
 * ProcessRIFFFile: all that is needed from the file, then the sound is
 * played.
 */
static void ProcessRIFFFile(FileHandle fh)
{
    WavPlay wp;
    byte b[4];
    MemHandle dac = 0;

    memset(&wp, 0, sizeof(wp));
    wp.fileHandle = fh;
    if (FindRIFFChunk(fh, "fmt "))
	return;
    if (ProcessRIFFFormatChunk(&wp))
	goto freeExtra;
    if (FindRIFFChunk(fh, "data"))
	goto freeExtra;
    if (ReadN(fh, b, 4))
	goto freeExtra;
    wp.chunkSize = LE32(b);
    wp.fileInfo.FFD_dataSize = wp.chunkSize;
    wp.fileInfo.FFD_bytesLeft = wp.chunkSize;
    wp.fileInfo.FFD_dataOffset = FilePos(fh, 0, FILE_POS_RELATIVE);
    if (SoundAllocSampleStream(&dac))
	goto freeExtra;
    wp.dacHandle = dac;
    if (SoundEnableSampleStream(dac, SP_STANDARD, wp.fileInfo.FFD_sampleRate,
				wp.fileInfo.FFD_formatMID,
				wp.fileInfo.FFD_format) == 0) {
	/* Grab the exclusive lock now, so that other threads trying to
	 * play wait, and other clients can block until we're done. */
	WavLockExclusive();
	PlaySound(&wp);
	SoundDisableSampleStream(dac);
	WavUnlockExclusive();
    }
    SoundFreeSampleStream(dac);
freeExtra:
    if (wp.extraHan)
	MemFree(wp.extraHan);
}

/*
 * GetFileFormat: is the file a sample sound file?  0: RIFF/WAVE, 1:
 * FORM/AIFF; -1: none of them.
 */
static int GetFileFormat(FileHandle fh)
{
    byte h[ID_STRING_LENGTH + 4 + FORMAT_STRING_LENGTH];

    if (ReadN(fh, h, sizeof(h)))
	return -1;
    if (!memcmp(h, "RIFF", 4))
	return memcmp(h + 8, "WAVE", 4) ? -1 : 0;
    if (!memcmp(h, "FORM", 4))
	return memcmp(h + 8, "AIFF", 4) ? -1 : 1;
    return -1;
}

/*
 * PlaySoundFromFile: plays a sound from the open file.  Not at all if the
 * sound is turned off by "sound" in [ui] of the ini file.
 */
void PlaySoundFromFile(FileHandle file)
{
    Boolean on;

    if (InitFileReadBoolean("ui", "sound", &on) || !on)
	return;
    if (GetFileFormat(file) == 0)		/* SFF_RIFF */
	ProcessRIFFFile(file);
}

/*
 * WavPlaySoundAndDestroyThread: the thread's routine: the block of the
 * path and the name is its argument.
 */
static word WavPlaySoundAndDestroyThread(word block)
{
    MemHandle mh = (MemHandle) block;
    WavFilePathBlock *wfpb = (WavFilePathBlock *) MemLock(mh);
    FileHandle fh;

    if (wfpb) {
	FilePushDir();
	if (FileSetCurrentPath(wfpb->WFPB_disk, wfpb->WFPB_path)) {
	    fh = FileOpen(wfpb->WFPB_file,
			  (FE_DENY_WRITE << 4) | FA_READ_ONLY);
	    if (fh) {
		PlaySoundFromFile(fh);
		FileClose(fh, FALSE);
	    }
	}
	FilePopDir();
	MemUnlock(mh);
	MemFree(mh);
    }
    return 0;
}

/* a name into a buffer, cut at its size */
static void CopyName(char *to, unsigned size, const char *from)
{
    unsigned n = 0;

    while (from[n] && n < size - 1) {
	to[n] = from[n];
	n++;
    }
    to[n] = 0;
}

/*
 * WavPlayFile: play the file in the directory (a disk and a path, the
 * disk may be a StandardPath, the path relative then) in a thread of its
 * own.
 */
void WavPlayFile(DiskHandle disk, const char *path, const char *fname)
{
    GeodeHandle me = GeodeGetCodeProcessHandle();
    MemHandle mh;
    WavFilePathBlock *wfpb;

    mh = MemAllocSetOwner(me, sizeof(WavFilePathBlock),
			  HF_SHARABLE | HF_SWAPABLE, HAF_LOCK);
    if (!mh)
	return;
    wfpb = (WavFilePathBlock *) MemDeref(mh);
    wfpb->WFPB_disk = disk;
    CopyName(wfpb->WFPB_path, sizeof(wfpb->WFPB_path), path);
    CopyName(wfpb->WFPB_file, sizeof(wfpb->WFPB_file), fname);
    MemUnlock(mh);
    if (!ThreadCreate(PRIORITY_UI, mh, WavPlaySoundAndDestroyThread,
		      WAV_OTHER_THREAD_STACK_SIZE, me))
	MemFree(mh);
}

/*
 * WavPlayInitSound: plays the sound the ini file names for the geode
 * token and the number.  The key in [sound] is
 * "c1_c2_c3_c4_manufID_enum", decimal; its value the name of a file in
 * "sounds" of the private data.
 */
void WavPlayInitSound(GeodeToken *token, word enumType)
{
    char key[50];
    MemHandle mh;
    word size;

    {
	char *p = key;
	int k;

	for (k = 0; k < 4; k++) {
	    p += UtilHex32ToAscii(p, (byte) token->GT_chars[k],
				  UHTAF_NULL_TERMINATE);
	    *p++ = '_';
	}
	p += UtilHex32ToAscii(p, token->GT_manufID, UHTAF_NULL_TERMINATE);
	*p++ = '_';
	UtilHex32ToAscii(p, enumType, UHTAF_NULL_TERMINATE);
    }
    if (InitFileReadStringBlock("sound", key, &mh,
				(InitFileReadFlags) (IFRF_READ_ALL), &size))
	return;
    WavPlayFile(SP_PRIVATE_DATA, "sounds", (const char *) MemLock(mh));
    MemUnlock(mh);
    MemFree(mh);
}
