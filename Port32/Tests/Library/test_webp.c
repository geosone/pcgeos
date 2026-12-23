/*
 * test_webp.c -- the WebP translation library (Library/Trans/Graphics/
 * Bitmap/Webp, webp.lib) on the WebP decoder (Library/WebpLib, webplib.lib),
 * impex and the Dib library, through the routines impex calls
 * (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: RIFF/WEBP, or not (a RIFF of another type, a
 *     file shorter than the header, a JPEG);
 *   - every lossy image of Library/WebpLib/tests/images (embedded,
 *     test_webplib_data.h) imported into a 24 bit bitmap: the size and the
 *     CRC-32 of its lines against the reference pixels libwebp made;
 *   - what is refused (a header with no chunks, half of an image): an error,
 *     and the library goes on with the next good file;
 *   - the export: not supported.
 */
#define XLAT		webp
#define XLAT_EXTRA_LIB	webplib
#define XLAT_TOP	"WEBPXTOP"
#define XLAT_VM		"WEBPX.VM"
#include "test_xlatbitmap.h"
#include "test_webplib_data.h"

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

/* one PackBits row of a bitmap into out (rowBytes) */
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
    CHECK((hdrOf.CB_simple.B_type & BMT_FORMAT) == BMF_24BIT);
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

static void ImportImages(void)
{
    unsigned i;

    for (i = 0; i < sizeof(webpImages) / sizeof(webpImages[0]); i++) {
	FileHandle f = MakeBig("IMG.WEB", webpImages[i].data,
			       *webpImages[i].size);
	word n = 99;
	VMChain chain = 0;
	TransError e;
	unsigned crc = 0;

	CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
	FilePos(f, 0, FILE_POS_START);
	e = ImportFile(f, &chain);
	CHECK(e == TE_NO_ERROR);
	if (e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain)) {
	    int bad = BitmapCrc(VMCHAIN_GET_VM_BLOCK(chain), webpImages[i].w,
				webpImages[i].h, &crc);

	    CHECK(!bad);
	    if (webpImages[i].hasRef && crc != webpImages[i].crc)
		printf("%s: CRC %08x, libwebp has %08x\n", webpImages[i].name,
		       crc, webpImages[i].crc);
	    else
		printf("%s: %dx%d %s\n", webpImages[i].name, webpImages[i].w,
		       webpImages[i].h, webpImages[i].hasRef ?
		       "as libwebp" : "imported");
	    if (webpImages[i].hasRef)
		CHECK(crc == webpImages[i].crc);
	    VMFreeVMChain(vm, chain);
	} else
	    CHECK(0);
	FileClose(f, FALSE);
    }
}

static void NotWebP(const char *name, const byte *data, word size)
{
    word n = 99;
    FileHandle f = MakeFile(name, data, size);

    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

/* an import that has to fail, and where the library is afterwards */
static void Refused(const char *name, const byte *data, unsigned long size)
{
    FileHandle f = MakeBig(name, data, size);
    VMChain chain = 0;
    TransError e = ImportFile(f, &chain);

    printf("%s: error %d\n", name, (int) e);
    CHECK(e != TE_NO_ERROR);
    FileClose(f, FALSE);
}

int main(int argc, char **argv)
{
    static const byte riffWave[12] = { 'R', 'I', 'F', 'F', 4, 0, 0, 0,
				       'W', 'A', 'V', 'E' };
    static const byte headerOnly[12] = { 'R', 'I', 'F', 'F', 4, 0, 0, 0,
					 'W', 'E', 'B', 'P' };
    static const byte jpeg[16] = { 0xFF, 0xD8, 0xFF, 0xE0 };
    static const byte shortRiff[6] = { 'R', 'I', 'F', 'F', 0, 0 };
    FileHandle f;
    VMChain chain = 0;
    TransError e;
    unsigned small = 0, i;

    (void) argc;
    if (XlatBoot(argv))
	return 1;

    /* the format */
    NotWebP("WAVE.WEB", riffWave, sizeof(riffWave));
    NotWebP("JPEG.WEB", jpeg, sizeof(jpeg));
    NotWebP("SHORT.WEB", shortRiff, sizeof(shortRiff));
    f = MakeFile("EMPTY.WEB", headerOnly, 0);
    {
	word n = 99;

	CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    }
    FileClose(f, FALSE);
    f = MakeFile("HEAD.WEB", headerOnly, sizeof(headerOnly));
    {
	word n = 99;

	CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    }
    FileClose(f, FALSE);

    /* the images */
    ImportImages();

    /* what fails: the header and nothing, half of a file; then a good one */
    Refused("HEAD.WEB", headerOnly, sizeof(headerOnly));
    for (i = 0; i < sizeof(webpImages) / sizeof(webpImages[0]); i++)
	if (*webpImages[i].size > 200 && !small++) {
	    Refused("HALF.WEB", webpImages[i].data, *webpImages[i].size / 2);
	    break;
	}
    f = MakeBig("AGAIN.WEB", webpImages[0].data, *webpImages[0].size);
    chain = 0;
    e = ImportFile(f, &chain);
    CHECK(e == TE_NO_ERROR);
    if (e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain))
	VMFreeVMChain(vm, chain);
    FileClose(f, FALSE);

    /* the export */
    f = MakeFile("OUT.WEB", NULL, 0);
    CHECK(ExportTo(f, 0, NULL, 0) == TE_EXPORT_NOT_SUPPORTED);
    FileClose(f, FALSE);

    return XlatDone();
}
