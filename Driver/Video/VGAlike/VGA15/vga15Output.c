/*
 * vga15Output.c -- after vga15Output.asm (and the pixel routines of
 * vga15Raster.asm, vga15Utils.asm): the drawing primitives of the device
 * part on the 1:5:5:5 frame buffer.  The rectangles, lines, bitmaps and
 * characters themselves are the C vidcom's.
 *
 * The mix modes work on the 16-bit pixel as the asm's ModeCLEAR ...
 * ModeOR did: the color is converted to 1:5:5:5 first.  A scan line may
 * cross the end of a VESA window: spans are drawn a window piece at a
 * time (VgaAt).
 */
#include "vga15.h"

static uint16_t Mix(uint16_t d, uint16_t c, MixMode m)
{
    switch (m) {
    case MM_CLEAR:	return 0;
    case MM_COPY:	return c;
    case MM_NOP:	return d;
    case MM_AND:	return (uint16_t) (d & c);
    case MM_INVERT:	return (uint16_t) ~d;
    case MM_XOR:	return (uint16_t) (d ^ c);
    case MM_SET:	return 0xffff;
    case MM_OR:		return (uint16_t) (d | c);
    default:		return c;
    }
}

static Boolean OnScreen(sword x, sword y)
{
    return vgaOpen && x >= 0 && y >= 0 && x < vgaW && y < vgaH;
}

void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    uint16_t *p;

    if (!OnScreen(x, y))
	return;
    p = VgaPixel(x, y);
    *p = Mix(*p, VgaTo555(color), mix);
}

void VidDevFillRect(sword left, sword top, sword right, sword bottom,
		    const VidDrawState *ds)
{
    sword x, y;
    uint16_t *p, c;
    byte m;

    if (!vgaOpen)
	return;
    if (left < 0)
	left = 0;
    if (top < 0)
	top = 0;
    if (right >= vgaW)
	right = (sword) (vgaW - 1);
    if (bottom >= vgaH)
	bottom = (sword) (vgaH - 1);
    if (left > right || top > bottom)
	return;
    c = VgaTo555(ds->VDS_color);
    for (y = top; y <= bottom; y++) {
	m = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	for (x = left; x <= right; ) {
	    dword n;
	    sword e;

	    /* to the end of the span or of the window */
	    p = (uint16_t *) VgaAt(VgaOffset(x, y), &n);
	    e = n / 2 < (dword) (right - x + 1) ? (sword) (x + n / 2)
						: (sword) (right + 1);
	    if (m == 0xff && ds->VDS_mix == MM_COPY)
		for (; x < e; x++)
		    *p++ = c;
	    else
		for (; x < e; x++, p++)
		    if (m & (0x80 >> (x & 7)))
			*p = Mix(*p, c, ds->VDS_mix);
	}
    }
}

/* CLR24GetPixel */
dword VidDevGetPixel(sword x, sword y)
{
    if (!OnScreen(x, y))
	return 0;
    return VgaFrom555(*VgaPixel(x, y));
}

/* a 24-bit device to GEOS: no raw value */
byte VidDevGetPixelRaw(sword x, sword y)
{
    (void) x;
    (void) y;
    return 0;
}

static uint16_t spanBuf[VGA15_MAX_WIDTH];

/* between the buffer and the screen at off, a window piece at a time */
static void Move(void *buf, dword off, dword len, Boolean toScreen)
{
    byte *b = buf, *p;
    dword n;

    while (len) {
	p = VgaAt(off, &n);
	if (n > len)
	    n = len;
	if (toScreen)
	    memcpy(p, b, n);
	else
	    memcpy(b, p, n);
	b += n;
	off += n;
	len -= n;
    }
}

void VidDevCopySpan(sword sx, sword sy, sword dx, sword dy, sword n)
{
    if (!vgaOpen || sy < 0 || dy < 0 || sy >= vgaH || dy >= vgaH)
	return;
    if (sx < 0) { n = (sword) (n + sx); dx = (sword) (dx - sx); sx = 0; }
    if (dx < 0) { n = (sword) (n + dx); sx = (sword) (sx - dx); dx = 0; }
    if (sx + n > vgaW)
	n = (sword) (vgaW - sx);
    if (dx + n > vgaW)
	n = (sword) (vgaW - dx);
    if (n <= 0)
	return;
    if (vgaFb) {
	memmove(VgaPixel(dx, dy), VgaPixel(sx, sy), (size_t) n * 2);
	return;
    }
    /* the window: through a buffer */
    Move(spanBuf, VgaOffset(sx, sy), (dword) n * 2, FALSE);
    Move(spanBuf, VgaOffset(dx, dy), (dword) n * 2, TRUE);
}
