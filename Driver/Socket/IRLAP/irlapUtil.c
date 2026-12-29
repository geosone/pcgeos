/*
 * irlapUtil.c -- the wire layer of the IRLAP driver, from irlapUtil.asm
 * (Port32/ABI.md 13ig): the frame check sequence (CalcFcs), the writer of
 * a frame (IrlapSendPacket, WriteEscapedBuffer), the reader of a frame
 * (HandleDataPacket, ProcessFrameHeader) and the random numbers.  The
 * frame is built in a buffer and read from a byte source; the glue to the
 * serial driver is the caller's (the asm called the stream driver byte by
 * byte).
 */
#include <geos.h>
#include <string.h>
#include "irlapInt.h"

/* the fcsTable of irlapUtil.asm: the table of the reflected CRC-16 with
 * the polynomial 0x8408 (0x0000, 0x1189, 0x2312 ...) */
static word fcsTable[256];
static Boolean fcsTableDone;

static void
FcsTableInit(void)
{
    word i, j, c;

    if (fcsTableDone) {
	return;
    }
    for (i = 0; i < 256; i++) {
	c = i;
	for (j = 0; j < 8; j++) {
	    c = (c & 1) ? (word) ((c >> 1) ^ 0x8408) : (word) (c >> 1);
	}
	fcsTable[i] = c;
    }
    fcsTableDone = TRUE;
}

/*
 * IrlapCalcFcs: CalcFcs; the check sequence of the bytes continued from
 * fcs (IRLAP_PPP_INIT_FCS at the start).
 */
word
IrlapCalcFcs(word fcs, const byte *data, word len)
{
    FcsTableInit();
    while (len--) {
	fcs = (word) ((fcs >> 8) ^ fcsTable[(fcs ^ *data++) & 0xff]);
    }
    return fcs;
}

/* WriteEscapedBuffer: the bytes with BOF, EOF and the escape byte
 * replaced by the escape and the byte xor 0x20; returns the new end or
 * NULL if the buffer is full */
static byte *
WriteEscaped(byte *out, byte *end, const byte *data, word len)
{
    while (len--) {
	byte b = *data++;

	if (b == IRLAP_BOF || b == IRLAP_EOF || b == IRLAP_CONTROL_ESCAPE) {
	    if (end - out < 2) {
		return NULL;
	    }
	    *out++ = IRLAP_CONTROL_ESCAPE;
	    *out++ = b ^ IRLAP_ESCAPE_COMPLEMENT;
	} else {
	    if (out == end) {
		return NULL;
	    }
	    *out++ = b;
	}
    }
    return out;
}

/*
 * IrlapEncodeFrame: IrlapSendPacket.  The frame as written to the line:
 * the BOFs (numBof extra ones and one), the address and control fields, for
 * a socket client the sequence word of an I frame or a UI frame, the data,
 * the inverted check sequence (low byte first), the EOF; all but the BOFs
 * and the EOF with the escapes.  The check sequence runs over the address
 * and control field, the sequence word and the data.  Returns the length,
 * or 0 if the buffer is too small.
 */
word
IrlapEncodeFrame(byte *out, word outSize, byte numBof, Boolean socketClient,
		 byte addr, byte ctrl, word seqInfo, const byte *data, word len)
{
    byte *p = out, *end = out + outSize;
    byte hdr[2], tail[2];
    word fcs, n;

    for (n = (word) numBof + 1; n; n--) {
	if (p == end) {
	    return 0;
	}
	*p++ = IRLAP_BOF;
    }
    hdr[0] = addr;
    hdr[1] = ctrl;
    fcs = IrlapCalcFcs(IRLAP_PPP_INIT_FCS, hdr, 2);
    p = WriteEscaped(p, end, hdr, 2);
    if (p == NULL) {
	return 0;
    }
    if (socketClient &&
	((ctrl & 0x01) == 0 ||			/* an I frame */
	 (ctrl & ~IUCF_PFBIT) == IUC_UI_CMD)) {	/* UI (IUR_UI_RSP is the same) */
	byte seq[2];

	seq[0] = (byte) seqInfo;
	seq[1] = (byte) (seqInfo >> 8);
	fcs = IrlapCalcFcs(fcs, seq, 2);
	p = WriteEscaped(p, end, seq, 2);
	if (p == NULL) {
	    return 0;
	}
    }
    if (len) {
	fcs = IrlapCalcFcs(fcs, data, len);
	p = WriteEscaped(p, end, data, len);
	if (p == NULL) {
	    return 0;
	}
    }
    fcs = (word) ~fcs;
    tail[0] = (byte) fcs;
    tail[1] = (byte) (fcs >> 8);
    p = WriteEscaped(p, end, tail, 2);
    if (p == NULL || p == end) {
	return 0;
    }
    *p++ = IRLAP_EOF;
    return (word) (p - out);
}

/* GetEscapedByteAL: the next byte, an escaped one unescaped; *escaped is
 * set for those; -1 if the source is closed */
static int
GetEscapedByte(IrlapByteSource *src, Boolean *escaped)
{
    int b = src->getByte(src->ctx);

    *escaped = FALSE;
    if (b < 0) {
	return -1;
    }
    if (b == IRLAP_CONTROL_ESCAPE) {
	b = src->getByte(src->ctx);
	if (b < 0) {
	    return -1;
	}
	*escaped = TRUE;
	return b ^ IRLAP_ESCAPE_COMPLEMENT;
    }
    return b;
}

/*
 * IrlapReadFrame: HandleDataPacket with ProcessFrameHeader.  Reads the
 * frame that follows (leading BOFs skipped) into data (the bytes after the
 * control field, without the check sequence); the address and control field
 * are in frame.  Returns TRUE (the carry of the asm) with *err set for
 * IC_MISDELIVERED_FRAME if the address is neither ours nor broadcast,
 * IC_FRAME_ABORTED for an EOF where the address belongs,
 * IC_BAD_FRAMING for a BOF inside the frame, IC_FRAME_TOO_LARGE if the
 * frame is larger than the buffer of its kind, IC_FRAME_TOO_SMALL,
 * IC_CRC_CORRUPT_FRAME, IC_PORT_CLOSED.  The buffer of an I frame is
 * IS_maxIFrameSizeIn + the check sequence + the sequence word (the socket
 * interface), of a U frame IRLAP_U_FRAME_MAX_SIZE and of an S frame
 * IRLAP_S_FRAME_MAX_SIZE; UI and test frames (U frames with these control
 * fields) have the buffer of an I frame.
 */
Boolean
IrlapReadFrame(IrlapStation *st, IrlapByteSource *src, byte *data,
	       word dataMax, IrlapRxFrame *frame, IrlapCondition *err)
{
    Boolean esc;
    int b;
    byte addr, ctrl, a, c;
    word limit, n = 0, fcs;

    /* ProcessFrameHeader: the address field; an EOF that was not escaped
     * aborts the frame, a BOF (also an escaped one) is skipped */
    for (;;) {
	b = GetEscapedByte(src, &esc);
	if (b < 0) {
	    { *err = IC_PORT_CLOSED; return TRUE; }
	}
	if (!esc && b == IRLAP_EOF) {
	    { *err = IC_FRAME_ABORTED; return TRUE; }
	}
	if (b == IRLAP_BOF) {
	    continue;
	}
	break;
    }
    addr = (byte) b;
    st->IS_lastCField = (word) ((st->IS_lastCField & 0x00ff) | (addr << 8));
    a = addr & ~IAF_CRBIT;
    if (a != IRLAP_BROADCAST_CONNECTION_ADDR &&
	a != (st->IS_connAddr & ~IAF_CRBIT)) {
	{ *err = IC_MISDELIVERED_FRAME; return TRUE; }
    }
    b = GetEscapedByte(src, &esc);
    if (b < 0) {
	{ *err = IC_PORT_CLOSED; return TRUE; }
    }
    ctrl = (byte) b;
    st->IS_lastCField = (word) ((st->IS_lastCField & 0xff00) | ctrl);
    if ((ctrl & 0x01) == 0) {
	limit = st->IS_maxIFrameSizeIn + 2 + 2;
    } else if ((ctrl & 0x02) == 0) {
	limit = IRLAP_S_FRAME_MAX_SIZE;
    } else if (ctrl == 0x03 || ctrl == 0x13 || ctrl == 0xf3 || ctrl == 0xe3) {
	limit = st->IS_maxIFrameSizeIn + 2 + 2;	/* UI and test frames */
    } else {
	limit = IRLAP_U_FRAME_MAX_SIZE;
    }
    frame->addr = addr;
    frame->ctrl = ctrl;
    c = ctrl & ~IUCF_PFBIT;
    frame->expedited = (c == IUC_UI_CMD && a != IRLAP_BROADCAST_CONNECTION_ADDR);
    frame->bufferSize = limit;

    /* HandleDataPacket: the bytes up to the EOF (the check sequence
     * included) */
    for (;;) {
	b = src->getByte(src->ctx);
	if (b < 0) {
	    { *err = IC_PORT_CLOSED; return TRUE; }
	}
	if (b == IRLAP_CONTROL_ESCAPE) {
	    b = src->getByte(src->ctx);
	    if (b < 0) {
		{ *err = IC_PORT_CLOSED; return TRUE; }
	    }
	    b ^= IRLAP_ESCAPE_COMPLEMENT;
	} else if (b == IRLAP_BOF) {
	    { *err = IC_BAD_FRAMING; return TRUE; }
	} else if (b == IRLAP_EOF) {
	    break;
	}
	if (n >= limit || n >= dataMax) {
	    { *err = IC_FRAME_TOO_LARGE; return TRUE; }
	}
	data[n++] = (byte) b;
    }
    if (n < 2) {
	{ *err = IC_FRAME_TOO_SMALL; return TRUE; }
    }
    {
	byte hdr[2];

	hdr[0] = addr;
	hdr[1] = ctrl;
	fcs = IrlapCalcFcs(IRLAP_PPP_INIT_FCS, hdr, 2);
	fcs = IrlapCalcFcs(fcs, data, n);
    }
    if (fcs != IRLAP_PPP_GOOD_FCS) {
	{ *err = IC_CRC_CORRUPT_FRAME; return TRUE; }
    }
    frame->dataSize = (word) (n - 2);
    return FALSE;
}

/* the random numbers (IrlapGenerateRandom8, IrlapGenerateRandom32,
 * IrlapGenConnAddr): the generator of the asm with its 16 bit arithmetic */
static word randomSeed;

void
IrlapSeedRandom(word seed)
{
    randomSeed = seed;
}

/* a number between 0 and max (the remainder of the rotated seed) */
byte
IrlapGenerateRandom8(byte max)
{
    dword prod;
    word x, dx;

    if (max == 0) {
	return 0;
    }
    prod = (dword) randomSeed * 0x4e6d;
    randomSeed = (word) prod;
    x = randomSeed;
    x = (word) ((x >> 4) | (x << 12));		/* four times ror ax, 1 */
    dx = (word) (255 * max);
    for (;;) {
	Boolean above = x > dx;

	x = (word) (x - dx);
	if (!above) {
	    break;
	}
    }
    x = (word) (x + dx);
    return (byte) (x % max);
}

dword
IrlapGenerateRandom32(void)
{
    dword a;

    do {
	/* ax = b1 + b2 << 8, dx = b3 << 8 + b4 */
	a = IrlapGenerateRandom8(255);
	a |= (dword) IrlapGenerateRandom8(255) << 8;
	a |= (dword) IrlapGenerateRandom8(255) << 24;
	a |= (dword) IrlapGenerateRandom8(255) << 16;
    } while (a == IRLAP_NULL_DEV_ADDR || a == IRLAP_BROADCAST_DEV_ADDR);
    return a;
}

/* a 7 bit connection address that is neither null nor the broadcast */
byte
IrlapGenConnAddr(void)
{
    byte a;

    do {
	a = IrlapGenerateRandom8(0xff) >> 1;
    } while (a == IRLAP_NULL_CONNECTION_ADDR ||
	     a == IRLAP_BROADCAST_CONNECTION_ADDR);
    return a;
}
