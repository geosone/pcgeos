/*
 * dumbcomOutput.c -- after dumbcomOutput.asm (DrawOptRect,
 * DrawNOTRect, DrawSpecialRect, DrawSolidRect and the ModeRoutines) and
 * the pixel routines of dumbcomRaster.asm: the drawing primitives of
 * the monochrome drivers.  The lines, bitmaps and characters themselves
 * are the C vidcom's.
 *
 * A rectangle is drawn a byte at a time as the asm drew a word: the
 * bits of the span and the draw mask, the pattern of SetDither, the mix
 * mode of the ModeRoutines (DumbMix, dumbcomUtils.c).
 *
 * VidDevGetPixel gives the color the pixel shows: black for a 0 bit (a
 * 1 bit on an inverse device), else white.  The asm's VidGetPixel gave
 * the entry of its two-entry palette the bit indexes (0 white, 1
 * black), which is the other way round on a normal device; the C vidcom
 * puts what it saved under the XOR region and the like back with
 * VidDevPutPixel, so the C part gives the color on the screen.
 * VidDevGetPixelRaw gives the bit, as the asm's ah.
 */
#include "dumbcom.h"

static Boolean OnScreen(sword x, sword y)
{
    return dumbOpen && x >= 0 && y >= 0 && x < dumbScreen.DS_width &&
	   y < dumbScreen.DS_height;
}

void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    DumbPattern p;
    byte *b, bit;

    if (!OnScreen(x, y))
	return;
    DumbSetDitherRGB(color & 0xffffff, &p);
    bit = (byte) (0x80 >> (x & 7));
    b = DumbShadowAt(x >> 3, y);
    *b = DumbMix(*b, bit, p.DP_pattern[y & 7], &p, mix);
    DumbWriteBytes(y, (word) (x >> 3), (word) (x >> 3));
}

void VidDevFillRect(sword left, sword top, sword right, sword bottom,
		    const VidDrawState *ds)
{
    DumbPattern p;
    sword y;
    word bx, bx0, bx1;
    byte *b, lm, rm, dm, m;

    if (!dumbOpen)
	return;
    if (left < 0)
	left = 0;
    if (top < 0)
	top = 0;
    if (right >= dumbScreen.DS_width)
	right = (sword) (dumbScreen.DS_width - 1);
    if (bottom >= dumbScreen.DS_height)
	bottom = (sword) (dumbScreen.DS_height - 1);
    if (left > right || top > bottom)
	return;
    DumbSetDither(ds, &p);
    bx0 = (word) (left >> 3);
    bx1 = (word) (right >> 3);
    lm = (byte) (0xff >> (left & 7));		/* leftMaskTable */
    rm = (byte) (0xff << (7 - (right & 7)));	/* rightMaskTable */
    for (y = top; y <= bottom; y++) {
	dm = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	b = DumbShadowAt(bx0, y);
	for (bx = bx0; bx <= bx1; bx++, b++) {
	    m = dm;
	    if (bx == bx0)
		m &= lm;
	    if (bx == bx1)
		m &= rm;
	    if (m)
		*b = DumbMix(*b, m, p.DP_pattern[y & 7], &p, ds->VDS_mix);
	}
	DumbWriteBytes(y, bx0, bx1);
    }
}

static Boolean Bit(sword x, sword y)
{
    return (*DumbShadowAt(x >> 3, y) & (0x80 >> (x & 7))) != 0;
}

dword VidDevGetPixel(sword x, sword y)
{
    if (!OnScreen(x, y))
	return 0;
    return Bit(x, y) != dumbScreen.DS_inverse ? 0xffffffUL : 0;
}

byte VidDevGetPixelRaw(sword x, sword y)
{
    return (byte) (OnScreen(x, y) && Bit(x, y));
}

void VidDevCopySpan(sword sx, sword sy, sword dx, sword dy, sword n)
{
    static byte bits[DUMB_MAX_BPL * 8];
    sword i, w = dumbScreen.DS_width;
    byte *b;

    if (!dumbOpen || sy < 0 || dy < 0 || sy >= dumbScreen.DS_height ||
	dy >= dumbScreen.DS_height)
	return;
    if (sx < 0) { n = (sword) (n + sx); dx = (sword) (dx - sx); sx = 0; }
    if (dx < 0) { n = (sword) (n + dx); sx = (sword) (sx - dx); dx = 0; }
    if (sx + n > w)
	n = (sword) (w - sx);
    if (dx + n > w)
	n = (sword) (w - dx);
    if (n <= 0)
	return;
    for (i = 0; i < n; i++)
	bits[i] = (byte) Bit((sword) (sx + i), sy);
    for (i = 0; i < n; i++) {
	sword x = (sword) (dx + i);
	byte bit = (byte) (0x80 >> (x & 7));

	b = DumbShadowAt(x >> 3, dy);
	*b = (byte) (bits[i] ? *b | bit : *b & ~bit);
    }
    DumbWriteBytes(dy, (word) (dx >> 3), (word) ((dx + n - 1) >> 3));
}
