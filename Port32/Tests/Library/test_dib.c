/*
 * test_dib.c -- the bitmap metafile library (Library/Trans/Graphics/
 * Bitmap/Dib, dib.lib) through the routines impex calls (the entries of
 * Internal/dib.h) on the memory video driver:
 *   - the import of DIB files of 8, 4 and 1 bits into a huge bitmap: the
 *     size, the palette, the pixels (the scan lines last first, the
 *     padding gone), a bitmap in strips of the 5K buffer (the first
 *     strip the remainder, none a remainder), the resolution, the
 *     polarity of a monochrome bitmap;
 *   - what is no DIB for it: 24 bits (a custom text), not "BM",
 *     compressed, two planes, a short file;
 *   - the export of a huge bitmap in 8, 4 and 1 bits (the pixels as they
 *     were, the default palette) and of a graphics string in strips of
 *     50K, and the DIBs imported again; 24 bits as BGR;
 *   - an empty string, a clipboard format or a manufacturer that is not
 *     one.
 */
#define _GNU_SOURCE
#include <geos.h>
#include <geode.h>
#include <file.h>
#include <vm.h>
#include <hugearr.h>
#include <graphics.h>
#include <gstring.h>
#include <geoworks.h>
#include <xlatLib.h>
#include <Internal/videoDr.h>
#include <Internal/dib.h>
#include <heap.h>
#include "kernelC.h"
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char vidmem_geode[], dib_geode[], impex_geode[],
    ui_geode[], ansic_geode[], math_geode[];
extern const unsigned long vidmem_geode_size, dib_geode_size,
    impex_geode_size, ui_geode_size, ansic_geode_size, math_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

static GeodeHandle dib;
static VMFileHandle vm;

static TransError Import(FileHandle f, VMChain *chain, MemHandle *msg)
{
    MetafileImportRoutine *r = (MetafileImportRoutine *)
	ProcGetLibraryEntry(dib, IMPORT_CONVERT_TO_TRANSFER_ITEM);

    *msg = 0;
    return r(f, vm, NULL, chain, msg);
}

static TransError Export(FileHandle f, VMChain chain, word bits, word format,
			 word manufacturer)
{
    MetafileExportRoutine *r = (MetafileExportRoutine *)
	ProcGetLibraryEntry(dib, EXPORT_CONVERT_TO_DIB_METAFILE);
    ExportMetaInfo info;
    MemHandle msg = 0;

    info.EMI_bitCount = bits;
    info.EMI_clipboardFormat = format;
    info.EMI_manufacturerID = manufacturer;
    return r(chain, vm, f, &info, &msg);
}

/* a file with these bytes, at its start */
static FileHandle MakeFile(const char *name, const byte *data, word size)
{
    FileHandle f = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				    FILE_DENY_NONE, 0);

    CHECK(f != 0);
    if (size)
	CHECK(FileWrite(f, data, size, FALSE) == size);
    FilePos(f, 0, FILE_POS_START);
    return f;
}

static void Le16(byte *p, word v) { p[0] = (byte) v; p[1] = (byte) (v >> 8); }
static void Le32(byte *p, dword v)
{
    Le16(p, (word) v);
    Le16(p + 2, (word) (v >> 16));
}
static dword Rd32(const byte *p) { return p[0] | (p[1] << 8) | (p[2] << 16) |
				    ((dword) p[3] << 24); }
static word Rd16(const byte *p) { return p[0] | (p[1] << 8); }

/* the pixel of the test images: a value of 0 to (1 << bits) - 1 */
static unsigned PixelOf(int bits, int x, int y)
{
    return (x * 7 + y * 13 + (y / 5)) & ((1 << bits) - 1);
}

/* the default palette of GEOS (what the huge bitmaps have: the colors of a DIB
 * are mapped to it, so the test DIBs use its colors) */
static byte defPal[256 * 3];

/* the DIB of such an image: bottom-up, to long boundaries; the palette of
 * entry i: R i, G 255 - i, B 3i (bits 4: 17 i, ...) */
static word MakeDib(byte *out, int bits, int w, int h, dword xres,
		    dword compress, word planes, dword colorUsed,
		    const byte *pal, int palEntries)
{
    int scan = ((w * bits + 31) / 32) * 4, i, x, y;
    int entries = bits == 24 ? 0 : 1 << bits;
    dword off = 54 + palEntries * 4;
    byte *p;

    memset(out, 0, off + (dword) scan * h);
    out[0] = 'B'; out[1] = 'M';
    Le32(out + 2, off + (dword) scan * h);
    Le32(out + 10, off);
    Le32(out + 14, 40);
    Le32(out + 18, w);
    Le32(out + 22, h);
    Le16(out + 26, planes);
    Le16(out + 28, bits);
    Le32(out + 30, compress);
    Le32(out + 34, scan * h);
    Le32(out + 38, xres);
    Le32(out + 42, xres);
    Le32(out + 46, colorUsed);
    (void) entries;
    for (i = 0; i < palEntries; i++) {
	if (pal) {
	    memcpy(out + 54 + i * 4, pal + i * 4, 4);
	} else {
	    out[54 + i * 4 + 0] = defPal[i * 3 + 2];	/* B */
	    out[54 + i * 4 + 1] = defPal[i * 3 + 1];	/* G */
	    out[54 + i * 4 + 2] = defPal[i * 3 + 0];	/* R */
	}
    }
    for (y = 0; y < h; y++) {
	p = out + off + (dword) scan * (h - 1 - y);	/* bottom-up */
	for (x = 0; x < w; x++) {
	    unsigned v = PixelOf(bits, x, y);

	    if (bits == 8)
		p[x] = v;
	    else if (bits == 4)
		p[x / 2] |= x & 1 ? v : v << 4;
	    else if (bits == 1)
		p[x / 8] |= v << (7 - x % 8);
	}
    }
    return (word) (off + (dword) scan * h);
}

/* the pixel (x, y) of a huge bitmap and its header */
static CBitmap hdrOf;
static unsigned BitmapPixel(VMBlockHandle blk, int bits, int x, int y)
{
    void *elem;
    word size;
    const byte *p;
    unsigned v;

    HugeArrayLock(vm, blk, y, &elem, &size);
    p = elem;
    if (bits == 8)
	v = p[x];
    else if (bits == 4)
	v = x & 1 ? p[x / 2] & 15 : p[x / 2] >> 4;
    else
	v = (p[x / 8] >> (7 - x % 8)) & 1;
    HugeArrayUnlock(elem);
    return v;
}

/* the palette of a huge bitmap, copied: n entries of RGB */
static byte bmPal[256 * 3];
static word bmPalN;
static void *dirPtr;
static void LockDir(VMBlockHandle blk)
{
    EditableBitmap *dir;

    HugeArrayLockDir(vm, blk, (void **) &dir);
    dirPtr = dir;
    hdrOf = dir->EB_bm;
    bmPalN = 0;
    if (hdrOf.CB_palette) {
	const byte *p = (const byte *) &dir->EB_bm + hdrOf.CB_palette;

	bmPalN = Rd16(p);
	if (bmPalN > 256)
	    bmPalN = 0;
	memcpy(bmPal, p + 2, bmPalN * 3);
    }
}
static void UnlockDir(void) { HugeArrayUnlockDir(dirPtr); }

static byte inbuf[40000], outbuf[65535];

/* an image imported: the size, the type, the pixels (their colors: the
 * indices are the huge bitmap's own, as the colors of the DIB are mapped
 * to its palette) */
static void ImportCheck(const char *name, int bits, int w, int h, dword xres,
			int expectRes, int expectInvert)
{
    word size = MakeDib(inbuf, bits, w, h, xres, 0, 1, 0, NULL, 1 << bits);
    FileHandle f = MakeFile(name, inbuf, size);
    VMChain chain = 0;
    MemHandle msg;
    TransError e = Import(f, &chain, &msg);
    VMBlockHandle blk = VMCHAIN_GET_VM_BLOCK(chain);
    int x, y, bad = 0;

    CHECK(e == TE_NO_ERROR && blk != 0);
    if (e != TE_NO_ERROR) {
	printf("%s: TransError %d\n", name, (int) e);
	FileClose(f, FALSE);
	return;
    }
    LockDir(blk);
    CHECK(hdrOf.CB_simple.B_width == w && hdrOf.CB_simple.B_height == h);
    CHECK((hdrOf.CB_simple.B_type & BMT_FORMAT) ==
	  (bits == 8 ? BMF_8BIT : bits == 4 ? BMF_4BIT : BMF_MONO));
    CHECK(hdrOf.CB_xres == expectRes && hdrOf.CB_yres == expectRes);
    UnlockDir();
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned want = PixelOf(bits, x, y);
	    unsigned got = BitmapPixel(blk, bits, x, y);

	    if (bits == 1) {
		if (got != (expectInvert ? want ^ 1 : want))
		    bad++;
	    } else if (got >= bmPalN ||
		       memcmp(bmPal + got * 3, defPal + want * 3, 3))
		bad++;
	}
    CHECK(!bad);
    if (bad)
	printf("%s: %d pixels wrong\n", name, bad);
    VMFreeVMChain(vm, chain);
    FileClose(f, FALSE);
}

/* the DIB of an export, read from the file */
static word ReadAll(FileHandle f, byte *buf, word max)
{
    FilePos(f, 0, FILE_POS_START);
    return FileRead(f, buf, max, FALSE);
}

static void ErrorChecks(void)
{
    VMChain chain = 0;
    MemHandle msg;
    FileHandle f;
    word size;
    TransError e;

    /* 24 bits: a custom text */
    size = MakeDib(inbuf, 24, 4, 2, 0, 0, 1, 0, NULL, 0);
    f = MakeFile("E24.BMP", inbuf, size);
    e = Import(f, &chain, &msg);
    CHECK(e == TE_CUSTOM && msg != 0);
    if (e == TE_CUSTOM && msg) {
	const char *s = MemLock(msg);

	CHECK(strstr(s, "24-Bit") != NULL);
	MemUnlock(msg);
	MemFree(msg);
    }
    FileClose(f, FALSE);

    /* not "BM" */
    size = MakeDib(inbuf, 8, 4, 2, 0, 0, 1, 0, NULL, 256);
    inbuf[0] = 'X';
    f = MakeFile("EX.BMP", inbuf, size);
    CHECK(Import(f, &chain, &msg) == TE_IMPORT_ERROR);
    FileClose(f, FALSE);
    /* compressed */
    size = MakeDib(inbuf, 8, 4, 2, 0, 1, 1, 0, NULL, 256);
    f = MakeFile("EC.BMP", inbuf, size);
    CHECK(Import(f, &chain, &msg) == TE_IMPORT_ERROR);
    FileClose(f, FALSE);
    /* two planes */
    size = MakeDib(inbuf, 8, 4, 2, 0, 0, 2, 0, NULL, 256);
    f = MakeFile("EP.BMP", inbuf, size);
    CHECK(Import(f, &chain, &msg) == TE_IMPORT_ERROR);
    FileClose(f, FALSE);
    /* 16 bits */
    size = MakeDib(inbuf, 8, 4, 2, 0, 0, 1, 0, NULL, 256);
    Le16(inbuf + 28, 16);
    f = MakeFile("E16.BMP", inbuf, size);
    CHECK(Import(f, &chain, &msg) == TE_IMPORT_ERROR);
    FileClose(f, FALSE);
    /* a short file */
    f = MakeFile("ES.BMP", inbuf, 30);
    CHECK(Import(f, &chain, &msg) == TE_FILE_READ);
    FileClose(f, FALSE);
}

/* a bitmap of 1 bit with its own palette: dark first or light first */
static void MonoPolarity(void)
{
    static const byte blackWhite[8] = { 0, 0, 0, 0, 255, 255, 255, 0 };
    static const byte whiteBlack[8] = { 255, 255, 255, 0, 0, 0, 0, 0 };
    int pass;

    for (pass = 0; pass < 2; pass++) {
	word size = MakeDib(inbuf, 1, 10, 4, 0, 0, 1, 0,
			    pass ? whiteBlack : blackWhite, 2);
	FileHandle f = MakeFile("MONO.BMP", inbuf, size);
	VMChain chain = 0;
	MemHandle msg;
	int x, y, bad = 0;
	VMBlockHandle blk;

	CHECK(Import(f, &chain, &msg) == TE_NO_ERROR);
	blk = VMCHAIN_GET_VM_BLOCK(chain);
	/* GEOS has 1 for black: a DIB with 1 white (black first) is
	 * inverted, a DIB with 1 black as it is */
	for (y = 0; y < 4; y++)
	    for (x = 0; x < 10; x++) {
		unsigned v = PixelOf(1, x, y);

		if (BitmapPixel(blk, 1, x, y) != (pass ? v : v ^ 1))
		    bad++;
	    }
	CHECK(!bad);
	VMFreeVMChain(vm, chain);
	FileClose(f, FALSE);
    }
}

/* a DIB of the huge bitmap of an import, exported in the same bits, has
 * the colors of the file's pixels (the palette of the export is the
 * default one, as is that of the bitmap) */
static void RoundTrip(const char *name, int bits, int w, int h)
{
    static const byte bw[8] = { 0, 0, 0, 0, 255, 255, 255, 0 };
    word size = MakeDib(inbuf, bits, w, h, 0, 0, 1, 0, bits == 1 ? bw : NULL,
			1 << bits);
    FileHandle f = MakeFile(name, inbuf, size), g;
    VMChain chain = 0;
    MemHandle msg;
    word got;
    dword off = 54 + (dword) (1 << bits) * 4;
    int scan = ((w * bits + 31) / 32) * 4, x, y, bad = 0;

    CHECK(Import(f, &chain, &msg) == TE_NO_ERROR);
    FileClose(f, FALSE);
    g = FileCreate("OUT.BMP", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				  FILE_DENY_NONE, 0);
    CHECK(Export(g, chain, bits, CIF_BITMAP, MANUFACTURER_ID_GEOWORKS) ==
	  TE_NO_ERROR);
    got = ReadAll(g, outbuf, sizeof(outbuf));
    CHECK(got == off + (dword) scan * h);
    CHECK(outbuf[0] == 'B' && outbuf[1] == 'M');
    CHECK(Rd32(outbuf + 2) == got && Rd32(outbuf + 10) == off);
    CHECK(Rd32(outbuf + 14) == 40 && Rd32(outbuf + 18) == (dword) w &&
	  Rd32(outbuf + 22) == (dword) h && Rd16(outbuf + 26) == 1 &&
	  Rd16(outbuf + 28) == bits && Rd32(outbuf + 30) == 0);
    CHECK(Rd32(outbuf + 34) == (dword) scan * h);
    CHECK(Rd32(outbuf + 46) == (dword) (1 << bits));
    if (bits == 1) {
	/* black and white, the bits as they were */
	CHECK(memcmp(outbuf + 54, bw, 8) == 0);
	{
	    int r;

	    for (r = 0; r < h; r++) {
		byte mask = (byte) (0xff << (7 - (w - 1) % 8));
		int last = (w - 1) / 8;

		CHECK(!memcmp(outbuf + off + (dword) scan * r,
			      inbuf + off + (dword) scan * r, last) &&
		      ((outbuf[off + (dword) scan * r + last] ^
			inbuf[off + (dword) scan * r + last]) & mask) == 0);
	    }
	}
    } else {
	/* the default palette of GEOS, whose colors the file's pixels
	 * have */
	for (y = 0; y < h; y++)
	    for (x = 0; x < w; x++) {
		const byte *row = outbuf + off + (dword) scan * (h - 1 - y);
		unsigned idx = bits == 8 ? row[x]
		    : x & 1 ? row[x / 2] & 15 : row[x / 2] >> 4;
		const byte *q = outbuf + 54 + idx * 4;
		unsigned want = PixelOf(bits, x, y);

		if (q[2] != defPal[want * 3] || q[1] != defPal[want * 3 + 1] ||
		    q[0] != defPal[want * 3 + 2])
		    bad++;
	    }
	CHECK(!bad);
    }
    /* and imported again */
    FilePos(g, 0, FILE_POS_START);
    {
	VMChain again = 0;
	VMBlockHandle blk;

	bad = 0;
	CHECK(Import(g, &again, &msg) == TE_NO_ERROR);
	blk = VMCHAIN_GET_VM_BLOCK(again);
	LockDir(blk);
	UnlockDir();
	for (y = 0; y < h; y++)
	    for (x = 0; x < w; x++) {
		unsigned want = PixelOf(bits, x, y);
		unsigned px = BitmapPixel(blk, bits, x, y);

		if (bits == 1 ? px != (want ^ 1)
		    : px >= bmPalN ||
		      memcmp(bmPal + px * 3, defPal + want * 3, 3))
		    bad++;
	    }
	CHECK(!bad);
	VMFreeVMChain(vm, again);
    }
    FileClose(g, FALSE);
    VMFreeVMChain(vm, chain);
}

/* a graphics string of bands of three colors, the string of a size that
 * takes strips of 50K */
static const byte bandRgb[3][3] = { { 0xaa, 0, 0 }, { 0, 0xaa, 0 },
				    { 0, 0, 0xaa } };

static VMChain MakeBands(int w, int h)
{
    word blk = 0;
    GStateHandle g = GrCreateGString(vm, GST_VMEM, &blk);
    int y;

    for (y = 0; y < h; y += 10) {
	const byte *c = bandRgb[(y / 10) % 3];

	GrSetAreaColor(g, CF_RGB, c[0], c[1], c[2]);
	GrFillRect(g, 0, y, w, y + 10);
    }
    GrEndGString(g);
    GrDestroyGString(g, 0, GSKT_LEAVE_DATA);
    return VMCHAIN_MAKE_FROM_VM_BLOCK(blk);
}

static void StringExport(int bits, int gsW, int gsH)
{
    VMChain chain = MakeBands(gsW, gsH);
    FileHandle g = FileCreate("GS.BMP", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
					FILE_DENY_NONE, 0);
    word got, w, h;
    dword off;
    int scan, x, y, bad = 0, table = bits == 24 ? 0 : 1 << bits;
    TransError e;

    e = Export(g, chain, bits, CIF_GRAPHICS_STRING, MANUFACTURER_ID_GEOWORKS);
    if (e != TE_NO_ERROR)
	printf("string export, %d bits: TransError %d\n", bits, (int) e);
    CHECK(e == TE_NO_ERROR);
    got = ReadAll(g, outbuf, sizeof(outbuf));
    CHECK(got > 54);
    w = (word) Rd32(outbuf + 18);
    h = (word) Rd32(outbuf + 22);
    CHECK(w >= gsW - 1 && w <= gsW + 1 && h >= gsH - 1 && h <= gsH + 1);
    scan = ((w * bits + 31) / 32) * 4;
    off = 54 + table * 4;
    CHECK(Rd32(outbuf + 10) == off && Rd16(outbuf + 28) == bits);
    CHECK(got == off + (dword) scan * h && Rd32(outbuf + 2) == got);
    printf("string, %d bits: %dx%d, %u bytes\n", bits, (int) w, (int) h,
	   (unsigned) got);
    for (y = 0; y < gsH && y < h; y++) {
	const byte *row = outbuf + off + (dword) scan * (h - 1 - y);
	const byte *want = bandRgb[(y / 10) % 3];

	for (x = 2; x < gsW - 2; x += 37) {
	    byte rgb[3];

	    if (bits == 8) {
		const byte *q = outbuf + 54 + row[x] * 4;

		rgb[0] = q[2]; rgb[1] = q[1]; rgb[2] = q[0];
	    } else {
		rgb[0] = row[x * 3 + 2];	/* BGR */
		rgb[1] = row[x * 3 + 1];
		rgb[2] = row[x * 3 + 0];
	    }
	    if (memcmp(rgb, want, 3))
		bad++;
	}
    }
    CHECK(!bad);
    if (bad)
	printf("string, %d bits: %d samples wrong\n", bits, bad);
    FileClose(g, FALSE);
    VMFreeVMChain(vm, chain);
}

/* a string of more than 64K of DIB, whose rows are read by position: the
 * size, and the rows around the strips */
static void StringExportBig(int gsW, int gsH)
{
    VMChain chain = MakeBands(gsW, gsH);
    FileHandle g = FileCreate("BIG.BMP", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				       FILE_DENY_NONE, 0);
    int scan = (gsW + 3) & ~3, bad = 0, i;
    dword off = 54 + 1024, size;
    static const int rows[] = { 0, 1, 9, 10, 49, 50, 51, 199, 200, 201, 249,
				250, 251, 449, 450, 451, 499, 500, 501, 699,
				998, 999 };

    CHECK(Export(g, chain, 8, CIF_GRAPHICS_STRING, MANUFACTURER_ID_GEOWORKS) ==
	  TE_NO_ERROR);
    size = FilePos(g, 0, FILE_POS_END);
    CHECK(size == off + (dword) scan * gsH);
    for (i = 0; i < (int) (sizeof(rows) / sizeof(rows[0])); i++) {
	int y = rows[i];
	byte row[400], rgb[3];
	const byte *want, *q;

	if (y >= gsH)
	    continue;
	FilePos(g, off + (dword) scan * (gsH - 1 - y), FILE_POS_START);
	CHECK(FileRead(g, row, scan, FALSE) == scan);
	q = outbuf;
	FilePos(g, 54, FILE_POS_START);
	FileRead(g, outbuf, 1024, FALSE);
	q = outbuf + row[5] * 4;
	rgb[0] = q[2]; rgb[1] = q[1]; rgb[2] = q[0];
	want = bandRgb[(y / 10) % 3];
	if (memcmp(rgb, want, 3))
	    bad++;
    }
    CHECK(!bad);
    if (bad)
	printf("big string %dx%d: %d rows wrong\n", gsW, gsH, bad);
    FileClose(g, FALSE);
    VMFreeVMChain(vm, chain);
}

static void ExportErrors(void)
{
    VMChain chain = MakeBands(20, 20), empty;
    FileHandle g = FileCreate("EE.BMP", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				       FILE_DENY_NONE, 0);
    word blk = 0;
    GStateHandle gs = GrCreateGString(vm, GST_VMEM, &blk);

    CHECK(Export(g, chain, 8, CIF_GRAPHICS_STRING, 1) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    CHECK(Export(g, chain, 8, CIF_TEXT, MANUFACTURER_ID_GEOWORKS) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    GrEndGString(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    empty = VMCHAIN_MAKE_FROM_VM_BLOCK(blk);
    CHECK(Export(g, empty, 8, CIF_GRAPHICS_STRING,
		 MANUFACTURER_ID_GEOWORKS) == TE_NOTHING_TO_EXPORT);
    FileClose(g, FALSE);
    VMFreeVMChain(vm, chain);
    VMFreeVMChain(vm, empty);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GDIBTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);	/* the temporary files */
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/impex.geo", impex_geode, impex_geode_size);
    Put("SYSTEM/dib.geo", dib_geode, dib_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    drv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR, VIDEO_PROTO_MINOR,
			 &e);
    CHECK(drv != 0);
    if (!drv)
	return 1;
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, drv);
    {
	MemHandle pal = GrGetPalette(0, GPT_DEFAULT);

	CHECK(pal != 0);
	if (pal) {
	    memcpy(defPal, (byte *) MemLock(pal) + 2, sizeof(defPal));
	    MemFree(pal);
	}
    }
    FileSetStandardPath(SP_TOP);
    vm = VMOpen("DIB.VM", 0, VMO_CREATE_TRUNCATE, 0);
    CHECK(vm != 0);
    FileSetStandardPath(SP_SYSTEM);
    dib = GeodeUseLibrary("dib.geo", 0, 0, &e);
    CHECK(dib != 0);
    if (!dib) {
	printf("dib.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    FileSetStandardPath(SP_TOP);

    ImportCheck("I8A.BMP", 8, 7, 5, 3780, 96, 0);	/* one strip */
    ImportCheck("I8B.BMP", 8, 300, 50, 2835, 72, 0);	/* strips: 18, rem 14 */
    ImportCheck("I8C.BMP", 8, 300, 36, 0, 72, 0);	/* 2 strips, no rem */
    ImportCheck("I4.BMP", 4, 9, 6, 0, 72, 0);
    ImportCheck("I4B.BMP", 4, 200, 90, 0, 72, 0);
    ImportCheck("I1.BMP", 1, 13, 7, 0, 72, 1);		/* black first */
    MonoPolarity();
    ErrorChecks();
    RoundTrip("R8.BMP", 8, 101, 60);
    RoundTrip("R4.BMP", 4, 57, 33);
    RoundTrip("R1.BMP", 1, 45, 21);
    StringExport(8, 200, 300);		/* strips of 250 lines, the first 50 */
    StringExport(24, 80, 250);		/* of 208, the first 42 */
    StringExportBig(100, 1000);		/* 2 strips of 500, no remainder */
    StringExportBig(200, 700);		/* 3 strips: 200, 250, 250 */
    ExportErrors();

    VMClose(vm, FALSE);
    GeodeFreeLibrary(dib);
    if (fails)
	printf("%d failures\n", fails);
    else
	printf("ok\n");
    return fails != 0;
}
