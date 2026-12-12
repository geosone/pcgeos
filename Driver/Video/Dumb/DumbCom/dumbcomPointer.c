/*
 * dumbcomPointer.c -- after dumbcomPointer.asm: the pointer of the
 * monochrome drivers (VidHidePtr, VidShowPtr, VidMovePtr, VidSetPtr,
 * CondHidePtr, CondShowPtr, DrawCursor, EraseCursor) and pBasic of
 * vidcomTables.asm.
 *
 * As in the asm: a 16x16 pointer of two words a line, the 0s (the
 * inverse of the mask) and the 1s (the picture; on an inverse device
 * the picture XOR the mask); a screen bit is (screen AND 0s) XOR 1s:
 * mask 1 picture 1 white, 1 0 black, 0 1 inverted, 0 0 the screen.  It
 * starts hidden (cursorCount 1).  The asm saved what was under it in a
 * buffer of its own; here the shadow (dumbcom.h) is what is under it:
 * the pointer is drawn over the screen only and erased by writing the
 * shadow's bytes again.
 */
#include "dumbcom.h"

static byte cursorCount = 1;		/* 0: shown */
static Boolean hiddenFlag;		/* CondHidePtr hid it */
static sword cursorX, cursorY;
static sword hotX, hotY;
static word ptrZeros[CUR_SIZE], ptrOnes[CUR_SIZE];
static Boolean drawn;
static sword drawnL, drawnT;

static const byte pBasic[sizeof(PointerDef) + 64] = {
    16, 16, 0, 0,
    /* mask */
    0xe0, 0x00, 0xf8, 0x00, 0xfe, 0x00, 0x7f, 0x80,
    0x7f, 0xe0, 0x3f, 0xf8, 0x3f, 0xfc, 0x1f, 0xfc,
    0x1f, 0xf8, 0x0f, 0xf0, 0x0f, 0xf8, 0x07, 0xfc,
    0x07, 0xbe, 0x03, 0x1f, 0x00, 0x0f, 0x00, 0x07,
    /* image */
    0xe0, 0x00, 0x98, 0x00, 0x86, 0x00, 0x41, 0x80,
    0x40, 0x60, 0x20, 0x18, 0x20, 0x04, 0x10, 0x04,
    0x10, 0x38, 0x08, 0x10, 0x08, 0x88, 0x04, 0xc4,
    0x04, 0xa2, 0x03, 0x11, 0x00, 0x09, 0x00, 0x07
};

/* the byte columns the pointer at l covers */
static Boolean Columns(sword l, word *bx0, word *bx1)
{
    sword a = l < 0 ? 0 : l, b = (sword) (l + CUR_SIZE - 1);

    if (b >= dumbScreen.DS_width)
	b = (sword) (dumbScreen.DS_width - 1);
    if (a > b)
	return FALSE;
    *bx0 = (word) (a >> 3);
    *bx1 = (word) (b >> 3);
    return TRUE;
}

static void EraseCursor(void)
{
    sword y;
    word bx0, bx1;

    if (!drawn)
	return;
    drawn = FALSE;
    if (!dumbOpen || !Columns(drawnL, &bx0, &bx1))
	return;
    for (y = drawnT; y < drawnT + CUR_SIZE; y++)
	DumbWriteBytes(y, bx0, bx1);
}

/* DrawCursor / DrawCursorLow: the lines on the screen, clipped */
static void DrawCursor(void)
{
    byte buf[CUR_SIZE / 8 + 1];
    sword l = (sword) (cursorX - hotX), t = (sword) (cursorY - hotY);
    sword y, x;
    word bx0, bx1, bx;

    if (!dumbOpen || drawn)
	return;
    drawn = TRUE;
    drawnL = l;
    drawnT = t;
    if (!Columns(l, &bx0, &bx1))
	return;
    for (y = t; y < t + CUR_SIZE; y++) {
	if (y < 0 || y >= dumbScreen.DS_height)
	    continue;
	memcpy(buf, DumbShadowAt(bx0, y), (size_t) (bx1 - bx0 + 1));
	for (bx = bx0; bx <= bx1; bx++) {
	    byte z = 0xff, o = 0, k;

	    for (k = 0; k < 8; k++) {
		word bit;

		x = (sword) (bx * 8 + k - l);
		if (x < 0 || x >= CUR_SIZE)
		    continue;
		bit = (word) (0x8000 >> x);
		if (!(ptrZeros[y - t] & bit))
		    z = (byte) (z & ~(0x80 >> k));
		if (ptrOnes[y - t] & bit)
		    o = (byte) (o | (0x80 >> k));
	    }
	    buf[bx - bx0] = (byte) ((buf[bx - bx0] & z) ^ o);
	}
	DumbWriteRaw(y, bx0, bx1, buf);
    }
}

void VidDevHidePtr(void)
{
    if (++cursorCount == 1)
	EraseCursor();
}

void VidDevShowPtr(void)
{
    if (!cursorCount)
	return;
    if (!--cursorCount)
	DrawCursor();
}

void VidDevMovePtr(sword x, sword y)
{
    if (cursorCount) {
	cursorX = x;
	cursorY = y;
	return;
    }
    EraseCursor();
    cursorX = x;
    cursorY = y;
    DrawCursor();
}

/* VidSetPtr: the 0s are the inverse of the mask, the 1s the picture;
 * an inverse device takes the picture XOR the mask */
void VidDevSetPtr(const PointerDef *pd)
{
    const byte *m, *d;
    word y, w, h, bpl;

    if (!cursorCount)
	EraseCursor();
    if (!pd)
	pd = (const PointerDef *) pBasic;
    hotX = pd->PD_hotX;
    hotY = pd->PD_hotY;
    /* 16x16 in the asm (EC: VIDEO_ONLY_SUPPORTS_16x16_CURSORS); smaller
     * ones are taken too, the rest of the 16x16 left as the screen */
    w = (word) (pd->PD_width & PDW_WIDTH);
    h = pd->PD_height;
    bpl = (word) ((w + 7) / 8);
    m = (const byte *) (pd + 1);
    d = m + bpl * h;
    for (y = 0; y < CUR_SIZE; y++) {
	word mw = 0, dw = 0;

	if (y < h && bpl) {
	    mw = (word) (m[y * bpl] << 8 | (bpl > 1 ? m[y * bpl + 1] : 0));
	    dw = (word) (d[y * bpl] << 8 | (bpl > 1 ? d[y * bpl + 1] : 0));
	    if (w < CUR_SIZE) {
		mw &= (word) (0xffff << (CUR_SIZE - w));
		dw &= (word) (0xffff << (CUR_SIZE - w));
	    }
	}
	ptrZeros[y] = (word) ~mw;
	ptrOnes[y] = dumbScreen.DS_inverse && !dumbScreen.DS_ptrPlain ?
		     (word) (dw ^ mw) : dw;
    }
    if (!cursorCount)
	DrawCursor();
}

void VidDevCondHidePtr(sword left, sword top, sword right, sword bottom)
{
    if (cursorCount || hiddenFlag || !drawn)
	return;
    if (right < drawnL || left > drawnL + CUR_SIZE - 1 ||
	bottom < drawnT || top > drawnT + CUR_SIZE - 1)
	return;
    hiddenFlag = TRUE;
    EraseCursor();
}

void VidDevCondShowPtr(void)
{
    if (!hiddenFlag)
	return;
    hiddenFlag = FALSE;
    DrawCursor();
}

void DumbPtrReset(void)
{
    drawn = FALSE;
    hiddenFlag = FALSE;
    cursorCount = 1;
}
