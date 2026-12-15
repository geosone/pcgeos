/*
 * test_xlatbitmap.h -- what the tests of the bitmap translation libraries
 * (bmp, pcx, ico, clp, tif, gif; Library/Trans/Graphics/Bitmap) share:
 * boot the kernel with the memory video driver, impex, the Dib library and
 * the library under test, call the routines impex calls (TR_GET_FORMAT,
 * TR_IMPORT, TR_EXPORT), make huge bitmaps from DIB files with the Dib
 * library and check the pixels of a huge bitmap.
 *
 * Before including: XLAT (the library's name, an identifier), XLAT_TOP (the
 * name of the test's directory) and XLAT_VM (the name of its VM file).
 * Optionally XLAT_EXTRA_LIB: a library of its own to put in SYSTEM (an
 * identifier, as XLAT).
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

#define XLAT_CAT_(a, b)	a##b
#define XLAT_CAT(a, b)	XLAT_CAT_(a, b)
#define XLAT_STR_(a)	#a
#define XLAT_STR(a)	XLAT_STR_(a)

extern const unsigned char vidmem_geode[], dib_geode[], impex_geode[],
    ui_geode[], ansic_geode[], math_geode[],
    XLAT_CAT(XLAT, _geode)[];
extern const unsigned long vidmem_geode_size, dib_geode_size,
    impex_geode_size, ui_geode_size, ansic_geode_size, math_geode_size,
    XLAT_CAT(XLAT, _geode_size);
#ifdef XLAT_EXTRA_LIB
/* a library the one under test uses (the jpeg library of jpeg.geo) */
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB2
/* and a second one (pnglib: zlib and extgraph) */
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB2, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB2, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB3
/* and a third (png: pnglib, zlib and extgraph) */
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB3, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB3, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB4
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB4, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB4, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB5
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB5, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB5, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB6
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB6, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB6, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB7
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB7, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB7, _geode_size);
#endif
#ifdef XLAT_EXTRA_LIB8
extern const unsigned char XLAT_CAT(XLAT_EXTRA_LIB8, _geode)[];
extern const unsigned long XLAT_CAT(XLAT_EXTRA_LIB8, _geode_size);
#endif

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

static GeodeHandle xlat, ansic, dibLib;
static VMFileHandle vm;
static byte defPal[256 * 3];

static void Le16(byte *p, word v) { p[0] = (byte) v; p[1] = (byte) (v >> 8); }
static __attribute__((unused)) void Le32(byte *p, dword v)
{
    Le16(p, (word) v);
    Le16(p + 2, (word) (v >> 16));
}
static __attribute__((unused)) dword Rd32(const byte *p) { return p[0] | (p[1] << 8) | (p[2] << 16) |
				    ((dword) p[3] << 24); }
static word Rd16(const byte *p) { return p[0] | (p[1] << 8); }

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

/* the entries of the library under test */
static TransError ImportFile(FileHandle f, VMChain *chain)
{
    TransImportRoutine *r = (TransImportRoutine *)
	ProcGetLibraryEntry(xlat, TR_IMPORT);
    ImportFrame frame;
    TransImportResult res;
    TransError e;

    memset(&frame, 0, sizeof(frame));
    memset(&res, 0, sizeof(res));
    frame.IF_sourceFile = f;
    frame.IF_transferVMFile = vm;
    e = r(&frame, &res);
    *chain = res.TIR_transferVMChain;
    if (e == TE_NO_ERROR)
	CHECK(res.TIR_clipboardFormat == CIF_BITMAP &&
	      res.TIR_manufacturerID == MANUFACTURER_ID_GEOWORKS);
    return e;
}

/* opts: the export options block (the library's own struct), 0 for none */
static TransError ExportTo(FileHandle f, VMChain chain, const void *opts,
			   word size)
{
    TransExportRoutine *r = (TransExportRoutine *)
	ProcGetLibraryEntry(xlat, TR_EXPORT);
    ExportFrame frame;
    MemHandle opt = 0, msg = 0;
    TransError e;

    if (opts) {
	opt = MemAlloc(size, HF_DYNAMIC, HAF_ZERO_INIT | HAF_LOCK);
	memcpy(MemDeref(opt), opts, size);
	MemUnlock(opt);
    }
    memset(&frame, 0, sizeof(frame));
    frame.EF_exportOptions = opt;
    frame.EF_outputFile = f;
    frame.EF_transferVMFile = vm;
    frame.EF_transferVMChain = chain;
    frame.EF_clipboardFormat = CIF_BITMAP;
    frame.EF_manufacturerID = MANUFACTURER_ID_GEOWORKS;
    e = r(&frame, &msg);
    if (opt)
	MemFree(opt);
    return e;
}

static TransError FormatOf(FileHandle f, word *n)
{
    TransGetFormatRoutine *r = (TransGetFormatRoutine *)
	ProcGetLibraryEntry(xlat, TR_GET_FORMAT);

    return r(f, n);
}

/* the pixel of the test images: a value of 0 to (1 << bits) - 1 */
static unsigned PixelOf(int bits, int x, int y)
{
    return (x * 7 + y * 13 + (y / 5)) & ((1 << bits) - 1);
}

static byte inbuf[40000], outbuf[65535];

/* a Windows 3.x DIB file (bottom-up, rows to long boundaries), the palette
 * of the default palette */
static word MakeDib(byte *out, int bits, int w, int h)
{
    int scan = ((w * bits + 31) / 32) * 4, i, x, y;
    dword off = 54 + (1 << bits) * 4;
    byte *p;

    memset(out, 0, off + (dword) scan * h);
    out[0] = 'B'; out[1] = 'M';
    Le32(out + 2, off + (dword) scan * h);
    Le32(out + 10, off);
    Le32(out + 14, 40);
    Le32(out + 18, w);
    Le32(out + 22, h);
    Le16(out + 26, 1);
    Le16(out + 28, bits);
    Le32(out + 34, (dword) scan * h);
    for (i = 0; i < (1 << bits); i++) {
	out[54 + i * 4 + 0] = defPal[i * 3 + 2];
	out[54 + i * 4 + 1] = defPal[i * 3 + 1];
	out[54 + i * 4 + 2] = defPal[i * 3];
    }
    for (y = 0; y < h; y++) {
	p = out + off + (dword) scan * (h - 1 - y);
	for (x = 0; x < w; x++) {
	    unsigned v = PixelOf(bits, x, y);

	    if (bits == 8)
		p[x] = v;
	    else if (bits == 4)
		p[x / 2] |= x & 1 ? v : v << 4;
	    else
		p[x / 8] |= v << (7 - x % 8);
	}
    }
    return (word) (off + (dword) scan * h);
}

/* the huge bitmap of such a DIB: made by the Dib library, not by the
 * library under test */
static __attribute__((unused)) VMChain DibChain(const char *name, int bits, int w, int h)
{
    MetafileImportRoutine *r = (MetafileImportRoutine *)
	ProcGetLibraryEntry(dibLib, IMPORT_CONVERT_TO_TRANSFER_ITEM);
    word size = MakeDib(inbuf, bits, w, h);
    FileHandle f = MakeFile(name, inbuf, size);
    VMChain chain = 0;
    MemHandle msg = 0;

    CHECK(r(f, vm, NULL, &chain, &msg) == TE_NO_ERROR);
    FileClose(f, FALSE);
    return chain;
}

/* the pixel (x, y) of a huge bitmap, its palette */
static byte bmPal[256 * 3];
static word bmPalN;
static CBitmap hdrOf;

static void LockDir(VMBlockHandle blk)
{
    EditableBitmap *dir;

    HugeArrayLockDir(vm, blk, (void **) &dir);
    hdrOf = dir->EB_bm;
    bmPalN = 0;
    if (hdrOf.CB_palette) {
	const byte *p = (const byte *) &dir->EB_bm + hdrOf.CB_palette;

	bmPalN = Rd16(p);
	if (bmPalN > 256)
	    bmPalN = 0;
	memcpy(bmPal, p + 2, bmPalN * 3);
    }
    HugeArrayUnlockDir(dir);
}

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

/* the bitmap has the colors of the test image (a monochrome one the
 * bits, inverted: GEOS has 1 for black and the file's color 0 is black) */
static int BadPixels(VMBlockHandle blk, int bits, int w, int h,
		     int invert)
{
    int x, y, bad = 0;

    LockDir(blk);
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned want = PixelOf(bits, x, y), got = BitmapPixel(blk, bits,
								   x, y);

	    if (bits == 1) {
		if (got != (invert ? want ^ 1 : want))
		    bad++;
	    } else if (got >= bmPalN ||
		       memcmp(bmPal + got * 3, defPal + want * 3, 3))
		bad++;
	}
    return bad;
}

static word ReadAll(FileHandle f, byte *buf, word max)
{
    FilePos(f, 0, FILE_POS_START);
    return FileRead(f, buf, max, FALSE);
}

/* the sample file of a test: imported, its colors and size checked */
static __attribute__((unused)) void ImportSample(const char *name, const byte *data, word size,
			 int bits, int w, int h, int invertMono)
{
    FileHandle f = MakeFile(name, data, size);
    VMChain chain = 0;
    TransError e = ImportFile(f, &chain);
    VMBlockHandle blk = VMCHAIN_GET_VM_BLOCK(chain);

    CHECK(e == TE_NO_ERROR && blk);
    if (e == TE_NO_ERROR && blk) {
	int bad = BadPixels(blk, bits, w, h, invertMono);

	if (bad)
	    printf("%s: %d bad pixels\n", name, bad);
	CHECK(!bad);
	CHECK(hdrOf.CB_simple.B_width == w && hdrOf.CB_simple.B_height == h);
	VMFreeVMChain(vm, chain);
    } else
	printf("%s: TransError %d\n", name, (int) e);
    FileClose(f, FALSE);
}

/* a DIB bitmap exported by the library into a file (opts: its options),
 * read back into outbuf (the size) and imported again: the colors are those
 * of the DIB */
static __attribute__((unused)) word RoundTripFile(const char *name, int bits, int w, int h,
			  const void *opts, word optsSize, int invertMono)
{
    VMChain chain = DibChain(name, bits, w, h), again = 0;
    FileHandle g = FileCreate("OUT.XLT", FILE_CREATE_TRUNCATE |
				  FILE_ACCESS_RW | FILE_DENY_NONE, 0);
    TransError e = ExportTo(g, chain, opts, optsSize);
    word got;

    CHECK(e == TE_NO_ERROR);
    got = ReadAll(g, outbuf, sizeof(outbuf));
    FilePos(g, 0, FILE_POS_START);
    e = ImportFile(g, &again);
    CHECK(e == TE_NO_ERROR);
    if (e == TE_NO_ERROR) {
	int bad = BadPixels(VMCHAIN_GET_VM_BLOCK(again), bits, w, h,
			    invertMono);

	if (bad)
	    printf("%s: %d bad pixels after the round trip\n", name, bad);
	CHECK(!bad);
	VMFreeVMChain(vm, again);
    } else
	printf("%s: TransError %d\n", name, (int) e);
    FileClose(g, FALSE);
    return got;
}

/* a file that is no bitmap of the format: an error, no chain */
static __attribute__((unused)) void NotThisFormat(const byte *junk, word size)
{
    FileHandle f = MakeFile("J.XLT", junk, size);
    VMChain chain = 0;
    word n = 99;

    CHECK(ImportFile(f, &chain) != TE_NO_ERROR);
    FilePos(f, 0, FILE_POS_START);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

/* boot, load the libraries; 0 if all is there */
static int XlatBoot(char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle drv;
    MemHandle pal;

    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, XLAT_TOP);
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/impex.geo", impex_geode, impex_geode_size);
    Put("SYSTEM/dib.geo", dib_geode, dib_geode_size);
#ifdef XLAT_EXTRA_LIB
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB2
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB2) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB2, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB2, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB3
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB3) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB3, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB3, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB4
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB4) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB4, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB4, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB5
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB5) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB5, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB5, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB6
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB6) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB6, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB6, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB7
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB7) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB7, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB7, _geode_size));
#endif
#ifdef XLAT_EXTRA_LIB8
    Put("SYSTEM/" XLAT_STR(XLAT_EXTRA_LIB8) ".geo",
	XLAT_CAT(XLAT_EXTRA_LIB8, _geode),
	XLAT_CAT(XLAT_EXTRA_LIB8, _geode_size));
#endif
    Put("SYSTEM/" XLAT_STR(XLAT) ".geo", XLAT_CAT(XLAT, _geode),
	XLAT_CAT(XLAT, _geode_size));
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    drv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR, VIDEO_PROTO_MINOR,
			 &e);
    CHECK(drv != 0);
    if (!drv)
	return 1;
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, drv);
    pal = GrGetPalette(0, GPT_DEFAULT);
    CHECK(pal != 0);
    if (pal) {
	memcpy(defPal, (byte *) MemLock(pal) + 2, sizeof(defPal));
	MemFree(pal);
    }
    FileSetStandardPath(SP_TOP);
    vm = VMOpen(XLAT_VM, 0, VMO_CREATE_TRUNCATE, 0);
    CHECK(vm != 0);
    FileSetStandardPath(SP_SYSTEM);
    /* the process is a client of ansic: its streams are kept in the
     * client's private data (impex is one in the real system) */
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    dibLib = GeodeUseLibrary("dib.geo", 0, 0, &e);
    CHECK(dibLib != 0);
    xlat = GeodeUseLibrary(XLAT_STR(XLAT) ".geo", 0, 0, &e);
    CHECK(xlat != 0);
    if (!xlat || !dibLib) {
	printf("%s.geo: GeodeLoadError %d\n", XLAT_STR(XLAT), (int) e);
	return 1;
    }
    FileSetStandardPath(SP_TOP);
    return 0;
}

static int XlatDone(void)
{
    VMClose(vm, FALSE);
    GeodeFreeLibrary(xlat);
    if (fails)
	printf("%d failures\n", fails);
    else
	printf("ok\n");
    return fails != 0;
}
