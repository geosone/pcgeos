/*
 * graphicsBitmapString.c -- after graphicsBitmapString.asm: code to
 * write a bitmap out to a gstring
 */
#include "graphicsInt.h"
#include <stdlib.h>
#include <hugearr.h>

/* SliceToString: the bytes of a bitmap (its first slice) as a graphics
 * string keeps it, the header, a complex bitmap's palette and the data
 * (packed: as far as its scan lines go); 0 if too large */
word GrBitmapStringSize(const Bitmap *bm)
{
    word lines, line = GrBitmapLineSize(bm->B_width, bm->B_type);
    const byte *data;
    dword size;

    if (bm->B_type & BMT_COMPLEX) {
	lines = GrBMComplex(bm)->CB_numScans;
	data = (const byte *) bm + GrBMComplex(bm)->CB_data;
    } else {
	lines = bm->B_height;
	data = (const byte *) (bm + 1);
    }
    if (bm->B_compact == BMC_PACKBITS || bm->B_compact == BMC_LZG) {
	byte *scratch = malloc((size_t) line * lines + 1);
	const byte *src = data;
	if (!scratch)
	    return 0;
	GrBMUnpack(bm->B_compact, &src, scratch, (dword) line * lines);
	free(scratch);
	size = (dword) (src - (const byte *) bm);
    } else
	size = (dword) (data - (const byte *) bm) + (dword) line * lines;
    return (word) (size <= 0xfff0 ? size : 0);
}

/* SliceToString of a slice after the first: GSE_BITMAP_SLICE, the size,
 * the CBitmap (CB_data right after it), the data; no palette */
static void RecordSlice(Handle gstring, const Bitmap *bm)
{
    const CBitmap *c = GrBMComplex(bm);
    word all = GrBitmapStringSize(bm), data, n;
    byte *e;
    CBitmap h;

    if (!all || all < c->CB_data)
	return;
    data = (word) (all - c->CB_data);
    n = (word) (sizeof(CBitmap) + data);
    e = malloc((size_t) n + 3);
    if (!e)
	return;
    h = *c;
    h.CB_data = sizeof(CBitmap);
    e[0] = GSE_BITMAP_SLICE;
    e[1] = (byte) n;
    e[2] = (byte) (n >> 8);
    memcpy(e + 3, &h, sizeof(h));
    memcpy(e + 3 + sizeof(h), (const byte *) bm + c->CB_data, data);
    (void) GrGSStore(gstring, e, (word) (n + 3));
    free(e);
}

/* BitmapToString: the element of a bitmap at x, y or (atCP) at the pen,
 * then the callback's slices; TRUE if the GState writes a graphics
 * string (the callback is used up then) */
Boolean BitmapToString(GStateHandle gstate, byte op, Boolean atCP,
			    sword x, sword y, const Bitmap *bm,
			    Bitmap *(*callback)(Bitmap *bm))
{
    Handle gstring = GrGStringOf(gstate);
    word n, scans;

    if (!gstring)
	return FALSE;
    if (!(n = GrBitmapStringSize(bm)))
	return TRUE;
    if (atCP)
	(void) GrGSRecord(gstate, op, "wr", n, bm, n);
    else
	(void) GrGSRecord(gstate, op, "wwwr", x, y, n, bm, n);
    if (!(bm->B_type & BMT_COMPLEX) || !callback)
	return TRUE;
    for (scans = GrBMComplex(bm)->CB_numScans; scans < bm->B_height;
	 scans = (word) (scans + GrBMComplex(bm)->CB_numScans)) {
	bm = callback((Bitmap *) bm);
	if (!bm || !GrBMComplex(bm)->CB_numScans)
	    break;
	RecordSlice(gstring, bm);
    }
    return TRUE;
}

/* WriteHugeArraySlice: the scan lines of one block of the huge array
 * from scan line *start on as a GSE_BITMAP_SLICE element: the size,
 * the CBitmap (CB_data right after it), the data; *start moved on */
static Boolean HugeSlice(Handle gstring, VMFileHandle file,
			 VMBlockHandle block, CBitmap *cbm, word scanSize)
{
    void *elem, *p;
    word size, n, total, i;
    byte *e;
    Boolean ok;

    n = (word) HugeArrayLock(file, block, cbm->CB_startScan, &elem, &size);
    if (!n || !elem)
	return FALSE;
    if (scanSize)
	total = (word) (n * scanSize);
    else {			/* compacted: the sizes of its scan lines */
	total = size;
	p = elem;
	for (i = 1; i < n; i++) {
	    word s2;
	    (void) HugeArrayNext(&p, &s2);
	    total = (word) (total + s2);
	}
	HugeArrayUnlock(p);
	n = (word) HugeArrayLock(file, block, cbm->CB_startScan, &elem,
				 &size);
    }
    cbm->CB_numScans = n;
    cbm->CB_data = sizeof(CBitmap);
    e = malloc((size_t) total + sizeof(CBitmap) + 3);
    ok = (Boolean) (e != NULL);
    if (ok) {
	word all = (word) (total + sizeof(CBitmap));
	e[0] = GSE_BITMAP_SLICE;
	e[1] = (byte) all;
	e[2] = (byte) (all >> 8);
	memcpy(e + 3, cbm, sizeof(CBitmap));
	memcpy(e + 3 + sizeof(CBitmap), elem, total);
	(void) GrGSStore(gstring, e, (word) (all + 3));
	free(e);
    }
    HugeArrayUnlock(elem);
    cbm->CB_startScan = (word) (cbm->CB_startScan + n);
    return ok;
}

/* HugeBitmapToString: a huge bitmap as a bitmap element at x, y (or at
 * the pen: atCP) of no scan lines, its CBitmap (not huge) and palette,
 * then each block of the huge array as a GSE_BITMAP_SLICE element; TRUE
 * if the GState writes a graphics string */
Boolean HugeBitmapToString(GStateHandle gstate, byte op, Boolean atCP,
			   sword x, sword y, VMFileHandle file,
			   VMBlockHandle block)
{
    Handle gstring = GrGStringOf(gstate);
    const HugeArrayDirectory *dir;
    const CBitmap *src;
    CBitmap cbm;
    word scanSize, pal = 0, n;
    const byte *palette = NULL;
    byte *e;
    void *d;

    if (!gstring)
	return FALSE;
    HugeArrayLockDir(file, block, &d);
    dir = d;
    scanSize = dir->HAD_size;
    src = (const CBitmap *) ((const byte *) dir +
			     sizeof(HugeArrayDirectory));
    cbm = *src;
    cbm.CB_simple.B_type &= (byte) ~BMT_HUGE;
    cbm.CB_startScan = 0;
    cbm.CB_numScans = 0;
    cbm.CB_palette = sizeof(CBitmap);
    if (cbm.CB_simple.B_type & BMT_PALETTE) {
	palette = (const byte *) src + src->CB_palette;
	pal = (word) (2 + 3 * (palette[0] | (palette[1] << 8)));
    }
    n = (word) (sizeof(CBitmap) + pal);
    e = malloc((size_t) n + 7);
    if (e) {
	word off = atCP ? 1 : 5;
	e[0] = op;
	if (!atCP) {
	    e[1] = (byte) x;
	    e[2] = (byte) ((word) x >> 8);
	    e[3] = (byte) y;
	    e[4] = (byte) ((word) y >> 8);
	}
	e[off] = (byte) n;
	e[off + 1] = (byte) (n >> 8);
	memcpy(e + off + 2, &cbm, sizeof(CBitmap));
	if (pal)
	    memcpy(e + off + 2 + sizeof(CBitmap), palette, pal);
	(void) GrGSStore(gstring, e, (word) (off + 2 + n));
	free(e);
    }
    HugeArrayUnlockDir(d);
    if (!e)
	return TRUE;
    /* the slices after it: no palette */
    cbm.CB_simple.B_type &= (byte) ~BMT_PALETTE;
    while (cbm.CB_startScan < cbm.CB_simple.B_height)
	if (!HugeSlice(gstring, file, block, &cbm, scanSize))
	    break;
    return TRUE;
}

/* BitmapToPath: while a path is defined, a bitmap is the rectangle it
 * covers (GR_DRAW_RECT; GR_DRAW_RECT_TO from the pen), of its size in
 * points (GrGetBitmapSize; the asm's ScaleBitmapSide multiplied by the
 * resolution over 72 where drawing divides); TRUE if so */
Boolean GrPathRect(GStateHandle gstate, Boolean atCP, sword x, sword y,
			XYValueAsDWord size)
{
    GState *gs = MemLock(gstate);
    Boolean path = (Boolean) (gs->GS_gstring &&
			      (gs->GS_pathFlags & PF_DEFINING_PATH));

    MemUnlock(gstate);
    if (!path)
	return FALSE;
    if (atCP) {
	XYValueAsDWord pen = GrGetCurPos(gstate);
	GrDrawRectTo(gstate, (sword) (DWORD_X(pen) + (sword) (word) size),
		     (sword) (DWORD_Y(pen) + (sword) (word) (size >> 16)));
    } else
	GrDrawRect(gstate, x, y, (sword) (x + (sword) (word) size),
		   (sword) (y + (sword) (word) (size >> 16)));
    return TRUE;
}
