/*
 * vgacomPointer.c -- after vgacomPointer.asm: the pointer of the planar
 * 16-color drivers (VidHidePtr, VidShowPtr, VidMovePtr, VidSetPtr,
 * CondHidePtr, CondShowPtr, DrawCursor, EraseCursor) and pBasic of
 * vidcomTables.asm.
 *
 * As in the asm: a 16x16 pointer; a pixel is (screen AND mask) XOR
 * picture on the four bits: mask 1 picture 1 white, 1 0 black, 0 1
 * inverted, 0 0 the screen.  It starts hidden (cursorCount 1).  The asm
 * saved what was under it in video memory off the screen; here the
 * shadow (vgacom.h) is what is under it: the pointer is drawn over the
 * screen only and erased by writing the shadow's bytes again.
 */
#include "vgacom.h"

static byte cursorCount = 1;		/* 0: shown */
static Boolean hiddenFlag;		/* CondHidePtr hid it */
static sword cursorX, cursorY;
static sword hotX, hotY;
static word ptrMask[CUR_SIZE], ptrImage[CUR_SIZE];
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
static void Columns(sword l, word *bx0, word *bx1)
{
    sword a = l < 0 ? 0 : l, b = (sword) (l + CUR_SIZE - 1);

    if (b >= vgaW)
	b = (sword) (vgaW - 1);
    *bx0 = (word) (a >> 3);
    *bx1 = (word) (b >> 3);
}

static void EraseCursor(void)
{
    sword y;
    word bx0, bx1;

    if (!drawn)
	return;
    drawn = FALSE;
    if (!vgaOpen || drawnL + CUR_SIZE <= 0 || drawnL >= vgaW)
	return;
    Columns(drawnL, &bx0, &bx1);
    for (y = drawnT; y < drawnT + CUR_SIZE; y++)
	VgaWriteBytes(y, bx0, bx1);
}

static void DrawCursor(void)
{
    static byte pix[(CUR_SIZE / 8 + 2) * 8];
    sword l = (sword) (cursorX - hotX), t = (sword) (cursorY - hotY);
    sword y, x;
    word bx0, bx1, i;

    if (!vgaOpen || drawn)
	return;
    drawn = TRUE;
    drawnL = l;
    drawnT = t;
    if (l + CUR_SIZE <= 0 || l >= vgaW)
	return;
    Columns(l, &bx0, &bx1);
    for (y = t; y < t + CUR_SIZE; y++) {
	if (y < 0 || y >= vgaH)
	    continue;
	memcpy(pix, VgaShadowAt(bx0 * 8, y), (size_t) (bx1 - bx0 + 1) * 8);
	for (i = 0; i < (word) (bx1 - bx0 + 1) * 8; i++) {
	    word bit;

	    x = (sword) (bx0 * 8 + i - l);
	    if (x < 0 || x >= CUR_SIZE)
		continue;
	    bit = (word) (0x8000 >> x);
	    if (!(ptrMask[y - t] & bit))
		pix[i] = 0;
	    if (ptrImage[y - t] & bit)
		pix[i] = (byte) (pix[i] ^ 0x0f);
	}
	VgaWritePixels(y, bx0, bx1, pix);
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

/* VidSetPtr: the mask (1: the screen goes) and the picture, a word a
 * line; the asm's AND mask is the inverse of the mask */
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
	/* (screen AND NOT mask) XOR picture */
	ptrMask[y] = (word) ~mw;
	ptrImage[y] = dw;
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

void VgaPtrReset(void)
{
    drawn = FALSE;
    hiddenFlag = FALSE;
    cursorCount = 1;
}
