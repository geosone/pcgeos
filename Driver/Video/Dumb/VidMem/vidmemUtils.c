/*
 * vidmemUtils.c -- the scan lines and pixels of the memory video
 * driver's bitmap (after vidmemUtils.asm: LockHugeBlock, NextHugeBlock,
 * and the pixel code of the format modules Mono, Clr4, Clr8, Clr24).
 *
 * A scan line is an element of the huge array: the mask first if the
 * bitmap has one ((width + 7) / 8 bytes), then the data.  The scan
 * lines of one data block are locked at a time (as bm_lastSeg) and
 * unlocked, dirty, at the end of the driver function.
 *
 * Pixels: monochrome 1 = black, MSB left; 4 bits two a byte, the high
 * nibble left; 8 bits a byte; 24 bits R, G, B.  4 and 8 bits are
 * palette indices (the bitmap's palette, or the default one): a color
 * is drawn as its nearest entry, and the mix modes work on the indices
 * as on the DOS16 color drivers.  Monochrome: the mix on the colors,
 * black where the result is dark, or, in BM_CLUSTERED_DITHER (the print
 * spooler's swaths), where the clustered dither of its luminance is
 * (CMYK/cmykDither.c).  Editing the mask (BM_EDIT_MASK) draws
 * monochrome into the mask.
 *
 * CMYK and CMY (the print spooler's swaths for the color printers): a
 * scan line is four planes of a bit a pixel, yellow, cyan, magenta and
 * black, as the CMYK module had them.  A color goes to cyan, magenta and
 * yellow as 255 less red, green and blue; in CMYK their minimum goes to
 * black (the undercolor removal of SetDither), and each is drawn in its
 * clustered dither pattern.  A pixel reads back as the RGB of its inks.
 * The mix modes work on that RGB.  Not ported: the color transfer
 * (correction) table of the printer driver (EB_color).
 */
#include "vidmem.h"

VMBitmap vmBM;
byte vmDefaultPalette[256 * 3];

/* CalcLineSize: the bytes of a scan line, the mask too */
word VMLineSize(word width, byte type)
{
    word bits = (word) ((width + 7) >> 3), n;

    switch (type & BMT_FORMAT) {
    case BMF_MONO:	n = bits; break;
    case BMF_4BIT:	n = (word) ((width + 1) >> 1); break;
    case BMF_8BIT:	n = width; break;
    case BMF_24BIT:	n = (word) (width * 3); break;
    default:		n = (word) (bits << 2); break;	/* CMYK */
    }
    if (type & BMT_MASK)
	n = (word) (n + bits);
    return n;
}

void VMSelect(VMFileHandle file, VMBlockHandle block, void *dir)
{
    const EditableBitmap *eb;
    const CBitmap *c;
    word maskBytes;

    VMRelease();
    vmBM.ownDir = (Boolean) (dir == NULL);
    if (!dir)
	HugeArrayLockDir(file, block, &dir);
    vmBM.file = file;
    vmBM.block = block;
    vmBM.dir = dir;
    eb = dir;
    c = EB_BM(dir);
    vmBM.width = c->CB_simple.B_width;
    vmBM.height = c->CB_simple.B_height;
    vmBM.lineSize = VMLineSize(vmBM.width, c->CB_simple.B_type);
    maskBytes = (word) ((vmBM.width + 7) >> 3);
    vmBM.format = (byte) (c->CB_simple.B_type & BMT_FORMAT);
    vmBM.dataOffset = (c->CB_simple.B_type & BMT_MASK) ? maskBytes : 0;
    vmBM.cluster = (Boolean) ((eb->EB_flags & BM_CLUSTERED_DITHER) &&
			      vmBM.format == BMF_MONO);
    if ((eb->EB_flags & BM_EDIT_MASK) && (c->CB_simple.B_type & BMT_MASK)) {
	vmBM.format = BMF_MONO;
	vmBM.dataOffset = 0;
	vmBM.cluster = FALSE;
    }
    if (c->CB_palette) {
	const byte *p = (const byte *) c + c->CB_palette;
	vmBM.nPal = (word) (p[0] | (p[1] << 8));
	vmBM.pal = p + 2;
    } else {
	vmBM.nPal = 256;
	vmBM.pal = vmDefaultPalette;
    }
    if (vmBM.nPal > 256)
	vmBM.nPal = 256;
    vmBM.line0 = NULL;
    vmBM.count = 0;
    vmBM.dirty = FALSE;
}

static void UnlockLines(void)
{
    if (vmBM.line0) {
	if (vmBM.dirty)
	    HugeArrayDirty(vmBM.line0);
	HugeArrayUnlock(vmBM.line0);
    }
    vmBM.line0 = NULL;
    vmBM.count = 0;
    vmBM.dirty = FALSE;
}

void VMRelease(void)
{
    UnlockLines();
    if (vmBM.file && vmBM.ownDir)
	HugeArrayUnlockDir(vmBM.dir);
    vmBM.file = 0;
    vmBM.dir = NULL;
}

/* LockHugeBlock: scan line y (its data or mask part); NULL off the
 * bitmap */
static byte *Line(sword y)
{
    void *p;
    word size;
    dword r;

    if (!vmBM.file || y < 0 || (word) y >= vmBM.height)
	return NULL;
    if (!vmBM.line0 || (word) y < vmBM.first ||
	(word) y >= vmBM.first + vmBM.count) {
	UnlockLines();
	r = HugeArrayLock(vmBM.file, vmBM.block, (dword) y, &p, &size);
	if (!HAL_COUNT(r))
	    return NULL;
	vmBM.line0 = p;
	vmBM.first = (word) y;
	vmBM.count = (word) HAL_COUNT(r);
    }
    return vmBM.line0 + (word) (y - vmBM.first) * vmBM.lineSize +
	   vmBM.dataOffset;
}

/* the four planes of a CMYK scan line: yellow, cyan, magenta, black */
#define CMYK_PLANE	((word) ((vmBM.width + 7) >> 3))

static dword CmykGet(const byte *p, sword x)
{
    byte bit = (byte) (0x80 >> (x & 7));
    word o = (word) (x >> 3);
    int r = 255, g = 255, b = 255;

    if (p[o + 3 * CMYK_PLANE] & bit)
	return 0;			/* black */
    if (p[o + CMYK_PLANE] & bit)
	r = 0;				/* cyan */
    if (p[o + 2 * CMYK_PLANE] & bit)
	g = 0;				/* magenta */
    if (p[o] & bit)
	b = 0;				/* yellow */
    return ((dword) r << 16) | ((dword) g << 8) | (dword) b;
}

/* SetDither's index of a level of 0 to 255: / 8, rounded */
#define CMYK_LEVEL(v)	(((v) >> 3) + (((v) >> 2) & 1))

static void CmykPut(byte *p, sword x, sword y, dword c)
{
    int cy = 255 - (int) ((c >> 16) & 0xff),
	ma = 255 - (int) ((c >> 8) & 0xff),
	ye = 255 - (int) (c & 0xff), k = 0;
    byte bit = (byte) (0x80 >> (x & 7)), on[4];
    word o = (word) (x >> 3), i;
    int col = x >> 3, row;

    if (vmBM.format == BMF_4CMYK) {	/* the undercolor removal */
	k = cy < ma ? cy : ma;
	if (ye < k)
	    k = ye;
	cy -= k;
	ma -= k;
	ye -= k;
    }
    row = y % 10;
    on[0] = vidmemDitherYellow[CMYK_LEVEL(ye)][y & 3];
    on[1] = vidmemDitherCyan[CMYK_LEVEL(cy)][row][col % 6 == 5 ? 0
							     : col % 6];
    on[2] = vidmemDitherMagenta[CMYK_LEVEL(ma)][row][col % 6 == 5 ? 0
								: col % 6];
    on[3] = vidmemDitherBlack[CMYK_LEVEL(k)][y % VM_DITHER_HEIGHT]
	[(col & 3) == 3 ? 0 : col & 3];
    for (i = 0; i < 4; i++) {
	byte *q = p + o + i * CMYK_PLANE;
	if (on[i] & bit)
	    *q |= bit;
	else
	    *q &= (byte) ~bit;
    }
}

static dword PalColor(byte i)
{
    const byte *e = vmBM.pal + 3 * (i < vmBM.nPal ? i : 0);

    return ((dword) e[0] << 16) | ((dword) e[1] << 8) | e[2];
}

/* the nearest entry of the bitmap's palette (the first n) */
static byte Nearest(dword c, word n)
{
    int r = (int) (c >> 16) & 0xff, g = (int) (c >> 8) & 0xff,
	b = (int) c & 0xff;
    dword best = 0xffffffffUL;
    word i, bi = 0;

    if (n > vmBM.nPal)
	n = vmBM.nPal;
    for (i = 0; i < n; i++) {
	const byte *e = vmBM.pal + 3 * i;
	int dr = e[0] - r, dg = e[1] - g, db = e[2] - b;
	dword d = (dword) (dr * dr + dg * dg + db * db);
	if (d < best) {
	    best = d;
	    bi = i;
	    if (!d)
		break;
	}
    }
    return (byte) bi;
}

static dword Mix(dword d, dword c, MixMode m, dword ones)
{
    switch (m) {
    case MM_CLEAR:	return 0;
    case MM_COPY:	return c;
    case MM_NOP:	return d;
    case MM_AND:	return d & c;
    case MM_INVERT:	return ~d & ones;
    case MM_XOR:	return d ^ c;
    case MM_SET:	return ones;
    case MM_OR:		return d | c;
    default:		return c;
    }
}

dword VidDevGetPixel(sword x, sword y)
{
    const byte *p = Line(y);

    if (!p || x < 0 || (word) x >= vmBM.width)
	return 0;
    switch (vmBM.format) {
    case BMF_MONO:
	return (p[x >> 3] & (0x80 >> (x & 7))) ? 0 : 0xffffffUL;
    case BMF_4BIT:
	return PalColor((byte) ((x & 1) ? p[x >> 1] & 0x0f : p[x >> 1] >> 4));
    case BMF_8BIT:
	return PalColor(p[x]);
    case BMF_4CMYK:
    case BMF_3CMY:
	return CmykGet(p, x);
    default:
	p += 3 * x;
	return ((dword) p[0] << 16) | ((dword) p[1] << 8) | p[2];
    }
}

/* the raw value (VidGetPixel's ah): the palette index of 4 and 8 bits,
 * the bit of monochrome (or of the mask); 24 bits and CMYK: 0 */
byte VidDevGetPixelRaw(sword x, sword y)
{
    const byte *p = Line(y);

    if (!p || x < 0 || (word) x >= vmBM.width)
	return 0;
    switch (vmBM.format) {
    case BMF_MONO:
	return (byte) ((p[x >> 3] & (0x80 >> (x & 7))) ? 1 : 0);
    case BMF_4BIT:
	return (byte) ((x & 1) ? p[x >> 1] & 0x0f : p[x >> 1] >> 4);
    case BMF_8BIT:
	return p[x];
    default:
	return 0;
    }
}

/* a pixel in color c (0x00RRGGBB) with mix mode m */
static void Put(byte *p, sword x, sword y, dword c, MixMode m)
{
    switch (vmBM.format) {
    case BMF_MONO: {
	byte bit = (byte) (0x80 >> (x & 7));
	dword d = (p[x >> 3] & bit) ? 0 : 0xffffffUL;
	/* MM_SET and MM_CLEAR draw the asm's setColor (1s: black) and
	 * resetColor (0s: white) of the memory driver (VidCom's
	 * SetResetColor, not CMM_ON_BLACK): set and clear bits, which
	 * is what a mask (BM_EDIT_MASK) needs */
	if (m == MM_SET)
	    d = 0;
	else if (m == MM_CLEAR)
	    d = 0xffffffUL;
	else
	    d = Mix(d, c, m, 0xffffffUL);
	if (MonoClusteredBlack(d, x, y))
	    p[x >> 3] |= bit;
	else
	    p[x >> 3] &= (byte) ~bit;
	break;
    }
    case BMF_4BIT: {
	byte *q = p + (x >> 1);
	byte d = (byte) ((x & 1) ? *q & 0x0f : *q >> 4);
	byte v = (byte) (Mix(d, Nearest(c, 16), m, 0x0f) & 0x0f);
	*q = (byte) ((x & 1) ? (*q & 0xf0) | v : (*q & 0x0f) | (v << 4));
	break;
    }
    case BMF_8BIT:
	p[x] = (byte) Mix(p[x], Nearest(c, 256), m, 0xff);
	break;
    case BMF_4CMYK:
    case BMF_3CMY:
	CmykPut(p, x, y, m == MM_COPY ? c
		: Mix(CmykGet(p, x), c, m, 0xffffffUL));
	break;
    default: {
	byte *q = p + 3 * x;
	dword d = ((dword) q[0] << 16) | ((dword) q[1] << 8) | q[2];
	d = Mix(d, c, m, 0xffffffUL);
	q[0] = (byte) (d >> 16);
	q[1] = (byte) (d >> 8);
	q[2] = (byte) d;
	break;
    }
    }
    vmBM.dirty = TRUE;
}

void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    byte *p = Line(y);

    if (p && x >= 0 && (word) x < vmBM.width)
	Put(p, x, y, color, mix);
}

void VidDevFillRect(sword left, sword top, sword right, sword bottom,
		    const VidDrawState *ds)
{
    sword x, y;

    if (!vmBM.file)
	return;
    if (left < 0)
	left = 0;
    if (top < 0)
	top = 0;
    if (right >= (sword) vmBM.width)
	right = (sword) (vmBM.width - 1);
    if (bottom >= (sword) vmBM.height)
	bottom = (sword) (vmBM.height - 1);
    for (y = top; y <= bottom; y++) {
	byte *p = Line(y);
	byte m = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	if (!p)
	    break;
	for (x = left; x <= right; x++)
	    if (m & (0x80 >> (x & 7)))
		Put(p, x, y, ds->VDS_color, ds->VDS_mix);
    }
}

/* n pixels of line sy from sx to line dy at dx, through a buffer (the
 * two lines may be in different blocks), right to left where the
 * destination is to the right on the same line */
#define SPAN_BUF	256

void VidDevCopySpan(sword sx, sword sy, sword dx, sword dy, sword n)
{
    dword buf[SPAN_BUF];
    Boolean back = (Boolean) (sy == dy && dx > sx);
    sword done = 0;

    while (done < n) {
	sword k = (sword) (n - done < SPAN_BUF ? n - done : SPAN_BUF);
	sword off = back ? (sword) (n - done - k) : done, i;
	for (i = 0; i < k; i++)
	    buf[i] = VidDevGetPixel((sword) (sx + off + i), sy);
	for (i = 0; i < k; i++)
	    VidDevPutPixel((sword) (dx + off + i), dy, buf[i], MM_COPY);
	done = (sword) (done + k);
    }
}

void VidDevUpdate(void)
{
    VMRelease();
}
