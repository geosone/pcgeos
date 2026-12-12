/*
 * vga8Pointer.c -- after vga8Pointer.asm: the pointer of the VESA
 * 256-color driver (VidHidePtr, VidShowPtr, VidMovePtr, VidSetPtr,
 * CondHidePtr, CondShowPtr, DrawCursor, EraseCursor) and pBasic of
 * vidcomTables.asm.
 *
 * As in the asm: a 16x16 pointer, or 32x32 with each pixel doubled (the
 * big pointer, ALLOW_BIG_MOUSE_POINTER: the hot spot doubled too); what
 * is under it is kept (backBuffer).  A pixel is (screen AND mask) XOR
 * picture: mask 1 picture 1 white, 1 0 black, 0 1 inverted, 0 0 the
 * screen; the picture is 0Fh, as in the asm: white is index 15 and the
 * inverted pixel the index XOR 0Fh.  It starts hidden (cursorCount 1).
 */
#include "vga8.h"

#define PTR_MAX	(CUR_SIZE * 2)

static byte cursorCount = 1;		/* 0: shown */
static Boolean hiddenFlag;		/* CondHidePtr hid it */
static sword cursorX, cursorY;
static sword hotX, hotY;
static byte cursorSize = CUR_SIZE;
static byte ptrAnd[PTR_MAX][PTR_MAX], ptrXor[PTR_MAX][PTR_MAX];
static Boolean drawn;
static sword drawnL, drawnT;
static byte backBuffer[PTR_MAX * PTR_MAX];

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

static void EraseCursor(void)
{
    sword x, y;
    const byte *u = backBuffer;

    if (!drawn)
	return;
    drawn = FALSE;
    if (!vgaOpen)
	return;
    for (y = 0; y < cursorSize; y++)
	for (x = 0; x < cursorSize; x++, u++)
	    if (drawnL + x >= 0 && drawnT + y >= 0 && drawnL + x < vgaW &&
		drawnT + y < vgaH)
		*VgaPixel(drawnL + x, drawnT + y) = *u;
}

static void DrawCursor(void)
{
    sword x, y, l = (sword) (cursorX - hotX), t = (sword) (cursorY - hotY);
    byte *u = backBuffer, *p;

    if (!vgaOpen || drawn)
	return;
    drawn = TRUE;
    drawnL = l;
    drawnT = t;
    for (y = 0; y < cursorSize; y++)
	for (x = 0; x < cursorSize; x++, u++) {
	    if (l + x < 0 || t + y < 0 || l + x >= vgaW || t + y >= vgaH)
		continue;
	    p = VgaPixel(l + x, t + y);
	    *u = *p;
	    *p = (byte) ((*p & ptrAnd[y][x]) ^ ptrXor[y][x]);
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

/* VidSetPtr: the mask and the picture, a byte a pixel */
void VidDevSetPtr(const PointerDef *pd)
{
    const byte *m, *d;
    word y, x, row, w, h, bpl;
    byte s = (byte) (cursorSize / CUR_SIZE);

    if (!cursorCount)
	EraseCursor();
    if (!pd)
	pd = (const PointerDef *) pBasic;
    hotX = (sword) (pd->PD_hotX * s);
    hotY = (sword) (pd->PD_hotY * s);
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
	for (x = 0; x < CUR_SIZE; x++) {
	    byte a = (mw & (0x8000 >> x)) ? 0 : 0xff;
	    byte o = (dw & (0x8000 >> x)) ? 0x0f : 0;
	    for (row = 0; row < s; row++) {
		ptrAnd[y * s + row][x * s] = a;
		ptrXor[y * s + row][x * s] = o;
		ptrAnd[y * s + row][x * s + s - 1] = a;
		ptrXor[y * s + row][x * s + s - 1] = o;
	    }
	}
    }
    if (!cursorCount)
	DrawCursor();
}

void VidDevCondHidePtr(sword left, sword top, sword right, sword bottom)
{
    if (cursorCount || hiddenFlag || !drawn)
	return;
    if (right < drawnL || left > drawnL + cursorSize - 1 ||
	bottom < drawnT || top > drawnT + cursorSize - 1)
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

void VgaPtrReset(Boolean big)
{
    drawn = FALSE;
    hiddenFlag = FALSE;
    cursorCount = 1;
    cursorSize = big ? CUR_SIZE * 2 : CUR_SIZE;
}
