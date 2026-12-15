/*
 * adpcm.c -- the IMA ADPCM and the Microsoft ADPCM decoders of the wav
 * library (after adpcm.asm, which has them from Microsoft's sample codec
 * and from SoX).  Both decode to 8-bit unsigned mono PCM: the high byte
 * of each 16-bit sample, plus 80h.
 *
 * Like the asm, the player reads the file into a buffer, decodes the
 * whole blocks in it, plays them, moves what is left to the start of the
 * buffer and reads on; only at the end of the file is a short block
 * decoded.
 */
#include "wavLocal.h"
#include <string.h>

/* --- IMA ADPCM */

#define IMAADPCM_HEADER_LENGTH	4

static const sbyte next_step[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const word step[89] = {
    7,     8,     9,    10,   11,    12,    13,    14,
    16,    17,    19,    21,   23,    25,    28,    31,
    34,    37,    41,    45,   50,    55,    60,    66,
    73,    80,    88,    97,   107,   118,   130,   143,
    157,   173,   190,   209,   230,   253,   279,   307,
    337,   371,   408,   449,   494,   544,   598,   658,
    724,   796,   876,   963,  1060,  1166,  1282,  1411,
    1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,
    3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,
    7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767
};

/* the sample after nEncSample, from nPredSample with step nStepSize */
static sword ImaSampleDecode(word nEncSample, sword nPredSample,
			     word nStepSize)
{
    sdword diff = 0, v;

    if (nEncSample & 4)
	diff += nStepSize;
    if (nEncSample & 2)
	diff += nStepSize >> 1;
    if (nEncSample & 1)
	diff += nStepSize >> 2;
    diff += nStepSize >> 3;
    if (nEncSample & 8)
	diff = -diff;
    v = (sdword) nPredSample + diff;
    if (v > 32767)
	v = 32767;
    else if (v < -32768)
	v = -32768;
    return (sword) v;
}

static int ImaNextStepIndex(word nEncSample, int nStepIndex)
{
    nStepIndex += next_step[nEncSample & 15];
    if (nStepIndex < 0)
	nStepIndex = 0;
    else if (nStepIndex > 88)
	nStepIndex = 88;
    return nStepIndex;
}

void WavDecodeIMAADPCM(const byte *src, word n, word blockAlign,
		       byte *dst, word *used, word *out)
{
    const byte *s = src;
    byte *d = dst;
    word srcLength = n;

    while (srcLength >= IMAADPCM_HEADER_LENGTH) {
	word blockLength = srcLength < blockAlign ? srcLength : blockAlign;
	sword pred;
	int idx;

	if (blockLength < IMAADPCM_HEADER_LENGTH)
	    break;
	srcLength -= blockLength;
	blockLength -= IMAADPCM_HEADER_LENGTH;
	pred = (sword) (word) (s[0] | (s[1] << 8));
	idx = s[2];
	if (idx > 88)
	    idx = 88;
	s += 4;
	*d++ = (byte) ((pred >> 8) + 128);
	while (blockLength--) {
	    byte b = *s++;
	    word e;

	    e = b & 0x0f;
	    pred = ImaSampleDecode(e, pred, step[idx]);
	    idx = ImaNextStepIndex(e, idx);
	    *d++ = (byte) ((pred >> 8) + 128);
	    e = b >> 4;
	    pred = ImaSampleDecode(e, pred, step[idx]);
	    idx = ImaNextStepIndex(e, idx);
	    *d++ = (byte) ((pred >> 8) + 128);
	}
    }
    *used = (word) (s - src);
    *out = (word) (d - dst);
}

/* --- Microsoft ADPCM */

#define MSADPCM_HEADER_LENGTH	7
#define MSADPCM_MIN_DELTA	16

static const word AdaptionTable[16] = {
    230, 230, 230, 230, 307, 409, 512, 614,
    768, 614, 512, 409, 307, 230, 230, 230
};

static sword LE16(const byte *p)
{
    return (sword) (word) (p[0] | (p[1] << 8));
}

void WavDecodeMSADPCM(const byte *src, word n, word blockAlign,
		      const byte *extra, byte *dst, word *used, word *out)
{
    const byte *s = src;
    byte *d = dst;
    word srcLength = n;
    word samplesPerBlock = (word) LE16(extra);
    word numCoeff = (word) LE16(extra + 2);
    const byte *coeff = extra + MSAWF_HEADER_SIZE;

    while (srcLength >= MSADPCM_HEADER_LENGTH) {
	word blkLength = srcLength < blockAlign ? srcLength : blockAlign;
	word count, nibbles;
	word nPred;
	sword curSample, oldSample;
	word iDelta;

	if (blkLength < MSADPCM_HEADER_LENGTH)
	    break;
	srcLength -= blkLength;
	blkLength -= MSADPCM_HEADER_LENGTH;
	nPred = s[0];
	iDelta = (word) LE16(s + 1);
	curSample = LE16(s + 3);
	oldSample = LE16(s + 5);
	s += MSADPCM_HEADER_LENGTH;
	if (nPred >= numCoeff) {		/* not a block: skip it */
	    s += blkLength;
	    continue;
	}
	/* the first two samples: the older, then the newer */
	*d++ = (byte) ((oldSample >> 8) + 128);
	*d++ = (byte) ((curSample >> 8) + 128);
	/* the samples the block holds by its bytes, by its header */
	count = (word) (blkLength * 2);
	nibbles = samplesPerBlock >= 2 ? (word) (samplesPerBlock - 2) : 0;
	if (nibbles < count)
	    count = nibbles;
	while (count) {
	    byte b = *s++;
	    int half;

	    blkLength--;
	    for (half = 0; half < 2 && count; half++, count--) {
		word err = half ? (word) (b & 0x0f) : (word) (b >> 4);
		sdword errDelta = (sdword) err, sum, v, prod;
		sword coef1 = LE16(coeff + nPred * 4);
		sword coef2 = LE16(coeff + nPred * 4 + 2);

		/* 1. predict from the last two samples (a fixed
		 * point number, 8 bits after the point) */
		sum = (sdword) curSample * coef1 + (sdword) oldSample * coef2;
		oldSample = curSample;
		/* 2. add the error: iDelta times the signed 4 bits;
		 * the result is 24 bits wide */
		if (err & 8)
		    errDelta = err | ~0xfL;
		prod = (sdword) (sword) iDelta * errDelta;
		v = (sdword) (((dword) (sum >> 8) + (dword) prod) & 0xffffff);
		if (v & 0x800000)
		    v |= ~0xffffffL;
		if (v > 32767)
		    v = 32767;
		else if (v < -32768)
		    v = -32768;
		curSample = (sword) v;
		/* 3. the step for the next */
		{
		    sdword nd = ((sdword) (sword) iDelta *
				 (sdword) AdaptionTable[err]) >> 8;

		    iDelta = (word) nd;
		    if (iDelta < MSADPCM_MIN_DELTA)
			iDelta = MSADPCM_MIN_DELTA;
		}
		*d++ = (byte) ((curSample >> 8) + 128);
	    }
	}
	s += blkLength;				/* the padding */
    }
    *used = (word) (s - src);
    *out = (word) (d - dst);
}

/* --- the players (PlaySoundIMAADPCM, PlaySoundMSADPCM) */

static void PlayADPCM(WavPlay *wp, Boolean ms)
{
    MemHandle inH, pcmH;
    byte *in, *pcm, *extra = NULL;
    word have = 0;

    inH = MemAlloc(ADPCM_IN_BUFFER_SIZE, HF_FIXED, 0);
    if (!inH)
	return;
    pcmH = MemAlloc(DATA_BUFFER_SIZE, HF_FIXED, 0);
    if (!pcmH) {
	MemFree(inH);
	return;
    }
    in = (byte *) MemDeref(inH);
    pcm = (byte *) MemDeref(pcmH);
    if (ms)
	extra = (byte *) MemDeref(wp->extraHan);
    for (;;) {
	word got = 0, convert, used = 0, out = 0, left;
	Boolean last;

	/* fill the buffer after what is left in it */
	if (WavReadDataFromFile(wp, in + have,
				(word) (ADPCM_IN_BUFFER_SIZE - have), &got))
	    break;
	have = (word) (have + got);
	/* Always convert whole blocks while possible; at the end of the
	 * file a partial block is all there is (the converter must start
	 * at the top of a block). */
	last = wp->fileInfo.FFD_bytesLeft == 0;
	convert = have;
	if (have > wp->fileInfo.FFD_blockAlign && !last &&
	    wp->fileInfo.FFD_blockAlign)
	    convert = (word) (have / wp->fileInfo.FFD_blockAlign *
			      wp->fileInfo.FFD_blockAlign);
	if (ms)
	    WavDecodeMSADPCM(in, convert, wp->fileInfo.FFD_blockAlign,
			     extra, pcm, &used, &out);
	else
	    WavDecodeIMAADPCM(in, convert, wp->fileInfo.FFD_blockAlign,
			      pcm, &used, &out);
	if (!out)
	    break;
	/* what was not used, to the start of the buffer */
	left = (word) (have - used);
	if (left)
	    memmove(in, in + used, left);
	have = left;
	if (WavPlayFromBuffer(wp, pcm, out))
	    break;
	if (wp->fileInfo.FFD_bytesLeft == 0)
	    break;
    }
    MemFree(pcmH);
    MemFree(inH);
}

void PlaySoundIMAADPCM(WavPlay *wp)
{
    PlayADPCM(wp, FALSE);
}

void PlaySoundMSADPCM(WavPlay *wp)
{
    PlayADPCM(wp, TRUE);
}
