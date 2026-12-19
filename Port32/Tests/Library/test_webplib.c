/*
 * test_webplib.c -- the WebP library (Library/WebpLib, webplib.geo) through
 * its entries (the order of webplib32.gp): WebPImportBegin, WebPImportNext,
 * WebPImportDestroy.
 *   - every lossy image of Library/WebpLib/tests/images (made by Pillow and
 *     desktop libwebp, embedded here, test_webplib_data.h): decoded row by
 *     row, the newly finished line ranges add up to the height, and the
 *     pixels of the huge bitmap (PackBits rows, unpacked here) have the
 *     CRC-32 of the reference .rgb that libwebp made (the files hold
 *     red, green, blue; the bitmap lines as well);
 *   - the file that has no reference (dau.webp) decodes to its size;
 *   - what is refused: a file that is no WebP, lossless (VP8L), alpha
 *     (ALPH), animation (ANIM), a truncated file, a size over 2048;
 *   - the API: no handle, Next after DONE, Destroy of no handle.
 */
#define XLAT		webplib
#define XLAT_TOP	"WEBPTOP"
#define XLAT_VM		"WEBP.VM"
#include "test_xlatbitmap.h"

#include <webplib.h>
#include "test_webplib_data.h"

typedef WebPResult BeginFn(FileHandle, VMFileHandle, WebPImportHandle *,
			   VMBlockHandle *, WebPImageInfo *);
typedef WebPResult NextFn(WebPImportHandle, word *, word *);
typedef void DestroyFn(WebPImportHandle);

static BeginFn *begin;
static NextFn *next;
static DestroyFn *destroy;

static unsigned Crc32(unsigned crc, const byte *p, unsigned long n)
{
    int k;

    crc = ~crc;
    while (n--) {
	crc ^= *p++;
	for (k = 0; k < 8; k++)
	    crc = (crc >> 1) ^ (0xedb88320u & -(crc & 1));
    }
    return ~crc;
}

/* a file of any size (FileWrite takes a word) */
static FileHandle MakeBig(const char *name, const byte *data,
			  unsigned long size)
{
    FileHandle f = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				    FILE_DENY_NONE, 0);
    unsigned long done = 0;

    CHECK(f != 0);
    while (done < size) {
	word n = size - done > 16384 ? 16384 : (word) (size - done);

	CHECK(FileWrite(f, data + done, n, FALSE) == n);
	done += n;
    }
    FilePos(f, 0, FILE_POS_START);
    return f;
}

/* one PackBits row of a bitmap into out (rowBytes); the bytes it took */
static int UnpackRow(const byte *src, word size, byte *out, word rowBytes)
{
    word in = 0, o = 0;

    while (in < size && o < rowBytes) {
	signed char c = (signed char) src[in++];

	if (c >= 0) {
	    word n = c + 1;

	    while (n-- && in < size && o < rowBytes)
		out[o++] = src[in++];
	} else if (c != -128 && in < size) {
	    word n = 1 - c;
	    byte v = src[in++];

	    while (n-- && o < rowBytes)
		out[o++] = v;
	}
    }
    return o == rowBytes;
}

/* the rows of the bitmap: CRC-32 over the 24 bit lines of w * 3 bytes */
static int BitmapCrc(VMBlockHandle blk, int w, int h, unsigned *crcP)
{
    static byte row[2048 * 3 + 16];
    unsigned crc = 0;
    int y, bad = 0;
    void *elem;
    word size;

    LockDir(blk);
    CHECK(hdrOf.CB_simple.B_width == w && hdrOf.CB_simple.B_height == h);
    for (y = 0; y < h; y++) {
	HugeArrayLock(vm, blk, y, &elem, &size);
	if (hdrOf.CB_simple.B_compact == BMC_PACKBITS) {
	    if (!UnpackRow(elem, size, row, w * 3))
		bad++;
	} else if (size >= w * 3)
	    memcpy(row, elem, w * 3);
	else
	    bad++;
	HugeArrayUnlock(elem);
	crc = Crc32(crc, row, w * 3);
    }
    *crcP = crc;
    return bad;
}

/* decode a file to the end; the bitmap, the ranges checked; 0 on a failure */
static VMBlockHandle Decode(FileHandle f, int w, int h, const char *name,
			    WebPResult *last)
{
    WebPImportHandle dec = 0;
    VMBlockHandle bmp = 0;
    WebPImageInfo info;
    WebPResult r;
    word first, count, expect = 0;
    int calls = 0;

    r = begin(f, vm, &dec, &bmp, &info);
    *last = r;
    if (r != WEBP_RESULT_OK) {
	CHECK(dec == 0 && bmp == 0);
	return 0;
    }
    CHECK(dec != 0 && bmp != 0);
    CHECK(info.width == w && info.height == h);
    for (;;) {
	r = next(dec, &first, &count);
	if (r != WEBP_RESULT_OK)
	    break;
	calls++;
	if (count == 0 || first != expect) {
	    printf("%s: range %u + %u, expected from %u\n", name, first, count,
		   expect);
	    CHECK(count != 0 && first == expect);
	    break;
	}
	expect += count;
    }
    *last = r;
    CHECK(r == WEBP_RESULT_DONE);
    CHECK(expect == h);
    CHECK(calls == (h + 15) / 16);
    /* DONE again */
    CHECK(next(dec, &first, &count) == WEBP_RESULT_DONE && count == 0);
    destroy(dec);
    return bmp;
}

static void DecodeAll(void)
{
    unsigned i;

    for (i = 0; i < sizeof(webpImages) / sizeof(webpImages[0]); i++) {
	FileHandle f = MakeBig("IMG.WEBP", webpImages[i].data,
			       *webpImages[i].size);
	WebPResult r;
	VMBlockHandle b = Decode(f, webpImages[i].w, webpImages[i].h,
				 webpImages[i].name, &r);
	unsigned crc = 0;
	int bad;

	CHECK(b != 0);
	if (b) {
	    bad = BitmapCrc(b, webpImages[i].w, webpImages[i].h, &crc);
	    if (bad)
		printf("%s: %d rows do not unpack\n", webpImages[i].name, bad);
	    CHECK(!bad);
	    if (webpImages[i].hasRef && crc != webpImages[i].crc)
		printf("%s: CRC %08x, libwebp has %08x\n", webpImages[i].name,
		       crc, webpImages[i].crc);
	    else
		printf("%s: %dx%d %s\n", webpImages[i].name, webpImages[i].w,
		       webpImages[i].h, webpImages[i].hasRef ?
		       "as libwebp" : "decoded");
	    if (webpImages[i].hasRef)
		CHECK(crc == webpImages[i].crc);
	    VMFreeVMChain(vm, VMCHAIN_MAKE_FROM_VM_BLOCK(b));
	}
	FileClose(f, FALSE);
    }
}

/* what the library refuses */
static WebPResult Refused(const byte *data, unsigned long size)
{
    FileHandle f = MakeBig("BAD.WEBP", data, size);
    WebPImportHandle dec = 0;
    VMBlockHandle bmp = 0;
    WebPImageInfo info;
    WebPResult r = begin(f, vm, &dec, &bmp, &info);

    if (r == WEBP_RESULT_OK) {
	destroy(dec);
	VMFreeVMChain(vm, VMCHAIN_MAKE_FROM_VM_BLOCK(bmp));
    } else
	CHECK(dec == 0 && bmp == 0);
    FileClose(f, FALSE);
    return r;
}

/* RIFF "WEBP" with one chunk of size 4 or the type's own */
static unsigned long Riff(byte *out, const char *type, unsigned size)
{
    memcpy(out, "RIFF", 4);
    Le32(out + 4, 4 + 8 + size);
    memcpy(out + 8, "WEBP", 4);
    memcpy(out + 12, type, 4);
    Le32(out + 16, size);
    memset(out + 20, 0, size);
    return 20 + size;
}

static void Refusals(void)
{
    static byte buf[256];
    unsigned long n;
    unsigned i;
    const byte *p16 = 0;
    unsigned long s16 = 0;

    CHECK(Refused((const byte *) "GIF89a, no WebP at all", 22) ==
	  WEBP_ERROR_WRONG_FORMAT);
    CHECK(Refused((const byte *) "RIFF", 4) == WEBP_ERROR_WRONG_FORMAT);
    n = Riff(buf, "VP8L", 8);
    CHECK(Refused(buf, n) == WEBP_ERROR_UNSUPPORTED);
    n = Riff(buf, "ALPH", 8);
    CHECK(Refused(buf, n) == WEBP_ERROR_UNSUPPORTED);
    n = Riff(buf, "ANIM", 6);
    CHECK(Refused(buf, n) == WEBP_ERROR_UNSUPPORTED);
    n = Riff(buf, "ANMF", 16);
    CHECK(Refused(buf, n) == WEBP_ERROR_UNSUPPORTED);
    /* a RIFF without an image */
    n = Riff(buf, "EXIF", 8);
    CHECK(Refused(buf, n) == WEBP_ERROR_CORRUPT);

    for (i = 0; i < sizeof(webpImages) / sizeof(webpImages[0]); i++)
	if (!strcmp(webpImages[i].name, "16x16")) {
	    p16 = webpImages[i].data;
	    s16 = *webpImages[i].size;
	}
    CHECK(p16 != 0 && s16 < sizeof(buf));
    if (p16 && s16 < sizeof(buf)) {
	/* cut short: the RIFF size is more than the file */
	memcpy(buf, p16, s16);
	CHECK(Refused(buf, s16 - 20) == WEBP_ERROR_CORRUPT);
	/* wider than 2048 */
	Le16(buf + 26, 2049);
	CHECK(Refused(buf, s16) == WEBP_ERROR_IMAGE_TOO_LARGE);
	/* a width of 0 */
	Le16(buf + 26, 0);
	CHECK(Refused(buf, s16) == WEBP_ERROR_CORRUPT);
	/* the start code is not there */
	memcpy(buf, p16, s16);
	buf[23] = 0;
	CHECK(Refused(buf, s16) == WEBP_ERROR_CORRUPT);
    }
}

static void ApiMisuse(void)
{
    WebPImportHandle dec = 0;
    VMBlockHandle bmp = 0;
    WebPImageInfo info;
    word first = 7, count = 7;

    CHECK(begin(0, vm, 0, &bmp, &info) == WEBP_ERROR_BAD_STATE);
    CHECK(begin(0, vm, &dec, 0, &info) == WEBP_ERROR_BAD_STATE);
    CHECK(begin(0, vm, &dec, &bmp, 0) == WEBP_ERROR_BAD_STATE);
    CHECK(next(0, &first, &count) == WEBP_ERROR_BAD_STATE &&
	  first == 0 && count == 0);
    CHECK(next(0, 0, &count) == WEBP_ERROR_BAD_STATE);
    destroy(0);			/* safe */
}

/* a damaged picture: the first partition is there, the rest is noise and
 * cut: the error is an error, never a crash */
static void Damaged(void)
{
    unsigned i;

    for (i = 0; i < sizeof(webpImages) / sizeof(webpImages[0]); i++) {
	static byte copy[5000];
	unsigned long size = *webpImages[i].size;
	FileHandle f;
	WebPImportHandle dec = 0;
	VMBlockHandle bmp = 0;
	WebPImageInfo info;
	WebPResult r;
	word first, count;
	unsigned long pos;

	if (strcmp(webpImages[i].name, "127x65") &&
	    strcmp(webpImages[i].name, "real-apple-128x96"))
	    continue;
	CHECK(size <= sizeof(copy));
	memcpy(copy, webpImages[i].data, size);
	/* a RIFF that ends in the middle of the token partitions: the
	 * container check refuses it; one with its sizes fixed, but the data
	 * zeroed from the middle on, decodes to the end or stops with an error */
	for (pos = size / 2; pos < size; pos++)
	    copy[pos] = (byte) (pos * 31);
	f = MakeBig("DMG.WEBP", copy, size);
	r = begin(f, vm, &dec, &bmp, &info);
	CHECK(r == WEBP_RESULT_OK);
	if (r == WEBP_RESULT_OK) {
	    int calls = 0;

	    while ((r = next(dec, &first, &count)) == WEBP_RESULT_OK)
		calls++;
	    printf("%s damaged: %d rows, then %d\n", webpImages[i].name, calls,
		   (int) r);
	    CHECK(r == WEBP_RESULT_DONE || r == WEBP_ERROR_CORRUPT ||
		  r == WEBP_ERROR_READ);
	    if (r != WEBP_RESULT_DONE)	/* an error is final */
		CHECK(next(dec, &first, &count) == WEBP_ERROR_BAD_STATE);
	    destroy(dec);
	    VMFreeVMChain(vm, VMCHAIN_MAKE_FROM_VM_BLOCK(bmp));
	}
	FileClose(f, FALSE);
    }
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    begin = ProcGetLibraryEntry(xlat, 0);
    next = ProcGetLibraryEntry(xlat, 1);
    destroy = ProcGetLibraryEntry(xlat, 2);
    CHECK(begin && next && destroy);

    DecodeAll();
    Refusals();
    ApiMisuse();
    Damaged();

    return XlatDone();
}
