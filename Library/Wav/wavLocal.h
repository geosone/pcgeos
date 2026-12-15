/*
 * wavLocal.h -- the wav library in C (Port32): its data and the routines
 * its files share.  The asm is wavManager.asm and the files it includes;
 * the C files lie beside them:
 *
 *   wav.c	the API, the RIFF/WAVE reader, the PCM player (wav.asm)
 *   adpcm.c	the IMA and the Microsoft ADPCM decoders (adpcm.asm)
 *
 * Port32 (Port32/ABI.md): the routines take their arguments the C way (the
 * asm's register versions and their C stubs are one routine), the data of
 * the file is read into blocks of the heap, the playing thread is a
 * ThreadCreate thread of the library.
 */
#ifndef WAVLOCAL_H
#define WAVLOCAL_H

#include <geos.h>
#include <geode.h>
#include <file.h>
#include <heap.h>
#include <thread.h>
#include <timer.h>
#include <initfile.h>
#include <system.h>
#include <sound.h>
#include <Internal/semInt.h>

#define ID_STRING_LENGTH	4
#define FORMAT_STRING_LENGTH	4

/* the buffer of PCM data we play from, and the one of the ADPCM data we
 * decode (ADPCM expands 2:1, so the latter must be at most half the
 * former) */
#define DATA_BUFFER_SIZE	8192
#define ADPCM_IN_BUFFER_SIZE	4096

#define MONO			1
#define STEREO			2

#define WAVE_FORMAT_PCM		1
#define WAVE_FORMAT_ADPCM	2
#define WAVE_FORMAT_IMA_ADPCM	0x11

#define WAV_OTHER_THREAD_STACK_SIZE	1024

/* FileFormatFlags */
#define FFF_16_TO_8_BITS	0x02	/* low byte of 16-bit PCM dropped */
#define FFF_UNDERSAMPLE		0x01	/* every other sample skipped */

typedef struct {
    SampleFormat	FFD_format;
    word		FFD_formatMID;
    word		FFD_sampleRate;
    word		FFD_blockAlign;
    byte		FFD_flags;
    dword		FFD_dataOffset;
    dword		FFD_dataSize;
    dword		FFD_bytesLeft;
} FileFormatDescriptor;

/* FormatChunkDescriptor, as the file has it (little endian, 16 bytes) */
#define FCD_SIZE	16

typedef struct {
    word	FCD_formatTag;
    word	FCD_numChannels;
    dword	FCD_samplesPerSec;
    dword	FCD_avgBytesPerSec;
    word	FCD_blockAlign;
    word	FCD_bitsPerSample;
} FormatChunkDescriptor;

/* the extra data of a Microsoft ADPCM format: MSADPCMWaveFormat
 * (samplesPerBlock, numCoeff), then the coefficient sets (two signed
 * words, 1/256 units, each); all little endian */
#define MSAWF_HEADER_SIZE	4

/* what ProcessRIFFFile's locals were: one sound being played */
typedef struct {
    FileHandle			fileHandle;
    FileFormatDescriptor	fileInfo;
    FormatChunkDescriptor	fmtChunkInfo;
    dword			chunkSize;
    dword			chunkRead;
    word			extraSize;
    MemHandle			extraHan;	/* the extra format data */
    MemHandle			dacHandle;	/* the sample stream */
} WavPlay;

/* --- wav.c */
/* play the bytes of the buffer (DATA_BUFFER_SIZE at most); TRUE if they
 * could not be played (the stream is gone) */
extern Boolean WavPlayFromBuffer(WavPlay *wp, const byte *buf, word n);
/* ReadDataFromFile: read up to max bytes of the data chunk to p;
 * *got is how many; TRUE on an error (the end of the file is none: the
 * bytes left are then none) */
extern Boolean WavReadDataFromFile(WavPlay *wp, byte *p, word max,
				   word *got);

/* --- adpcm.c: decode the blocks (blockAlign bytes, the last may be
 * short) of src[0..n) to 8-bit PCM at dst (DATA_BUFFER_SIZE); *used is how
 * much of src was consumed, *out how much PCM written */
extern void WavDecodeIMAADPCM(const byte *src, word n, word blockAlign,
			      byte *dst, word *used, word *out);
extern void WavDecodeMSADPCM(const byte *src, word n, word blockAlign,
			     const byte *extra, byte *dst, word *used,
			     word *out);
/* PlaySoundIMAADPCM, PlaySoundMSADPCM (the file's data is played) */
extern void PlaySoundIMAADPCM(WavPlay *wp);
extern void PlaySoundMSADPCM(WavPlay *wp);

#endif /* WAVLOCAL_H */
