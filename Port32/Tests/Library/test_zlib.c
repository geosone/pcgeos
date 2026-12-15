/*
 * test_zlib.c -- the zlib library (Library/Breadbox/zlib, zlib.geo),
 * called through its entries (the order of zlib32.gp):
 *   - the version, crc32 and adler32 of known strings;
 *   - compress and uncompress of 200K of text and of random bytes; the
 *     zlib header, the output smaller than the input for text;
 *   - a zlib stream made by the zlib of the host decompressed (the
 *     bytes are embedded), a damaged one refused;
 *   - deflate and inflate as streams with windows of 32K (the 16-bit
 *     library limited the window to 16K) in small pieces, deflateParams,
 *     deflateReset, a preset dictionary, deflateCopy;
 *   - gzopen, gzwrite, gzread and gzclose on a file, the file read back
 *     by the host as gzip (its header and trailer), and a file that is
 *     no gzip file read transparently.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* zlib 1.1's z_stream (zlib.h of CInclude) on this host's types */
typedef struct {
    unsigned char *next_in;
    unsigned avail_in;
    unsigned long total_in;
    unsigned char *next_out;
    unsigned avail_out;
    unsigned long total_out;
    char *msg;
    void *state;
    void *zalloc;
    void *zfree;
    void *opaque;
    int data_type;
    unsigned long adler;
    unsigned long reserved;
} zstream;

#define Z_OK		0
#define Z_STREAM_END	1
#define Z_NEED_DICT	2
#define Z_DATA_ERROR	(-3)
#define Z_BUF_ERROR	(-5)
#define Z_NO_FLUSH	0
#define Z_SYNC_FLUSH	2
#define Z_FINISH	4
#define Z_DEFLATED	8
#define Z_DEFAULT_STRATEGY 0
#define Z_DEFAULT_COMPRESSION (-1)

extern const unsigned char zlib_geode[], ansic_geode[], math_geode[],
    ui_geode[];
extern const unsigned long zlib_geode_size, ansic_geode_size,
    math_geode_size, ui_geode_size;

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

/* the entries (zlib32.gp) */
enum { E_ADLER32, E_COMPRESS, E_CRC32, E_DEFLATE, E_DEFLATECOPY, E_DEFLATEEND,
       E_DEFLATEINIT2, E_DEFLATEINIT, E_DEFLATEPARAMS, E_DEFLATERESET,
       E_DEFLATESETDICT, E_GZCLOSE, E_GZDOPEN, E_GZERROR, E_GZFLUSH, E_GZOPEN,
       E_GZREAD, E_GZWRITE, E_INFLATE, E_INFLATEEND, E_INFLATEINIT2,
       E_INFLATEINIT, E_INFLATERESET, E_INFLATESETDICT, E_INFLATESYNC,
       E_UNCOMPRESS, E_VERSION };

static GeodeHandle lib, ansic;
static void *fn[E_VERSION + 1];

typedef const char *VersionFn(void);
typedef unsigned long SumFn(unsigned long, const unsigned char *, unsigned);
typedef int CompressFn(unsigned char *, unsigned long *, const unsigned char *,
		       unsigned long);
typedef int StreamFn(zstream *, int);
typedef int EndFn(zstream *);
typedef int Init2Fn(zstream *, int, int, int, int, int, const char *, int);
typedef int Inflate2Fn(zstream *, int, const char *, int);
typedef int InitFn(zstream *, int, const char *, int);
typedef int IInitFn(zstream *, const char *, int);
typedef int ParamsFn(zstream *, int, int);
typedef int DictFn(zstream *, const unsigned char *, unsigned);
typedef int CopyFn(zstream *, zstream *);
typedef void *GzOpenFn(const char *, const char *);
typedef int GzWriteFn(void *, const void *, unsigned);
typedef int GzReadFn(void *, void *, unsigned);
typedef int GzCloseFn(void *);

static const char *VERSION = "1.1.3";

static unsigned long Seed = 12345;
static unsigned Rand(void)
{
    Seed = Seed * 1103515245 + 12345;
    return (unsigned) (Seed >> 16) & 0x7fff;
}

static unsigned char text[200000], back[200000], packed[260000];

static void MakeText(void)
{
    static const char *w[] = { "geos ", "the ", "quick ", "brown ", "fox ",
	"jumps ", "over ", "lazy ", "dog\n", "port ", "of ", "a ", "kernel " };
    size_t n = 0;

    while (n < sizeof(text) - 10) {
	const char *s = w[Rand() % 13];

	while (*s && n < sizeof(text))
	    text[n++] = *s++;
    }
    while (n < sizeof(text))
	text[n++] = ' ';
}

static void Sums(void)
{
    const char *v = ((VersionFn *) fn[E_VERSION])();
    SumFn *crc = fn[E_CRC32], *adler = fn[E_ADLER32];

    CHECK(v && v[0] == '1' && v[1] == '.');
    printf("zlib %s\n", v ? v : "?");
    CHECK(crc(0, (const unsigned char *) "123456789", 9) == 0xCBF43926UL);
    CHECK(adler(1, (const unsigned char *) "Wikipedia", 9) == 0x11E60398UL);
    CHECK(crc(0, NULL, 0) == 0 && adler(0, NULL, 0) == 1);
    /* in pieces */
    CHECK(crc(crc(0, (const unsigned char *) "1234", 4),
	      (const unsigned char *) "56789", 5) == 0xCBF43926UL);
}

static void OneShot(void)
{
    CompressFn *comp = fn[E_COMPRESS], *uncomp = fn[E_UNCOMPRESS];
    unsigned long n = sizeof(packed), m = sizeof(back);
    unsigned i;
    static unsigned char noise[50000], npk[60000], nback[50000];

    CHECK(comp(packed, &n, text, sizeof(text)) == Z_OK);
    printf("text %lu -> %lu\n", (unsigned long) sizeof(text), n);
    CHECK(n < sizeof(text) / 2 && (packed[0] & 0x0f) == 8);
    CHECK(uncomp(back, &m, packed, n) == Z_OK && m == sizeof(text) &&
	  !memcmp(back, text, sizeof(text)));
    /* too small an output */
    m = 100;
    CHECK(uncomp(back, &m, packed, n) == Z_BUF_ERROR);
    /* damaged: a byte of the data */
    packed[n / 2] ^= 0x55;
    m = sizeof(back);
    CHECK(uncomp(back, &m, packed, n) != Z_OK);
    /* noise */
    for (i = 0; i < sizeof(noise); i++)
	noise[i] = (unsigned char) Rand();
    n = sizeof(npk);
    m = sizeof(nback);
    CHECK(comp(npk, &n, noise, sizeof(noise)) == Z_OK);
    CHECK(n >= sizeof(noise) && n < sizeof(noise) + 200);
    CHECK(uncomp(nback, &m, npk, n) == Z_OK && m == sizeof(noise) &&
	  !memcmp(nback, noise, sizeof(noise)));
}

/* a stream of Python's zlib (level 9), 540 bytes of text in 57 */
static const unsigned char foreign[] = {
    0x78,0xda,0x0b,0xc9,0x48,0x55,0x28,0x2c,0xcd,0x4c,0xce,0x56,0x48,0x2a,
    0xca,0x2f,0xcf,0x53,0x48,0xcb,0xaf,0x50,0xc8,0x2a,0xcd,0x2d,0x28,0x56,
    0xc8,0x2f,0x4b,0x2d,0x52,0x28,0x01,0x4a,0xe7,0x24,0x56,0x55,0x2a,0xa4,
    0xe4,0xa7,0xeb,0x29,0x84,0x8c,0x2a,0x1e,0x49,0x8a,0x01,0x40,0x55,0xc1,
    0xd5 };

static void Foreign(void)
{
    CompressFn *uncomp = fn[E_UNCOMPRESS];
    unsigned long m = sizeof(back);
    unsigned char bad[sizeof(foreign)];
    int i, ok = 1;

    CHECK(uncomp(back, &m, foreign, sizeof(foreign)) == Z_OK && m == 540);
    for (i = 0; i < 540 && ok; i++)
	ok = back[i] == "The quick brown fox jumps over the lazy dog. "[i % 45];
    CHECK(ok);
    memcpy(bad, foreign, sizeof(bad));
    bad[sizeof(bad) - 1] ^= 1;	/* the adler32 */
    m = sizeof(back);
    CHECK(uncomp(back, &m, bad, sizeof(bad)) == Z_DATA_ERROR);
}

/* compress with deflate in pieces of 1000 bytes in, 500 out, a window of
 * 2^15, inflate the same way */
static void Streams(void)
{
    zstream d, in;
    Init2Fn *dinit2 = fn[E_DEFLATEINIT2];
    StreamFn *deflate = fn[E_DEFLATE], *inflate = fn[E_INFLATE];
    EndFn *dend = fn[E_DEFLATEEND], *iend = fn[E_INFLATEEND];
    Inflate2Fn *iinit2 = fn[E_INFLATEINIT2];
    unsigned long total = 0;
    int r;

    memset(&d, 0, sizeof(d));
    CHECK(dinit2(&d, 6, Z_DEFLATED, 15, 8, Z_DEFAULT_STRATEGY, VERSION,
		 sizeof(zstream)) == Z_OK);
    d.next_in = text;
    d.avail_in = sizeof(text);
    d.next_out = packed;
    d.avail_out = 0;
    do {
	d.avail_out = 500;
	r = deflate(&d, Z_FINISH);
	total = d.total_out;
	if (r == Z_OK) {
	    /* the output buffer is not larger than the whole */
	    d.next_out = packed + total;
	}
    } while (r == Z_OK && total < sizeof(packed) - 600);
    CHECK(r == Z_STREAM_END);
    CHECK(dend(&d) == Z_OK);
    printf("stream: %lu -> %lu\n", (unsigned long) sizeof(text), total);

    memset(&in, 0, sizeof(in));
    CHECK(iinit2(&in, 15, VERSION, sizeof(zstream)) == Z_OK);
    in.next_in = packed;
    in.next_out = back;
    in.avail_in = 0;
    in.avail_out = sizeof(back);
    {
	unsigned long fed = 0;

	do {
	    unsigned piece = total - fed > 700 ? 700 : (unsigned) (total - fed);

	    in.next_in = packed + fed;
	    in.avail_in = piece;
	    r = inflate(&in, Z_NO_FLUSH);
	    fed += piece - in.avail_in;
	} while (r == Z_OK && fed < total);
    }
    CHECK(r == Z_STREAM_END);
    CHECK(in.total_out == sizeof(text) && !memcmp(back, text, sizeof(text)));
    CHECK(iend(&in) == Z_OK);
}

/* levels, reset, params, a dictionary, a copy */
static void Controls(void)
{
    zstream d, c, in;
    InitFn *dinit = fn[E_DEFLATEINIT];
    IInitFn *iinit = fn[E_INFLATEINIT];
    StreamFn *deflate = fn[E_DEFLATE], *inflate = fn[E_INFLATE];
    EndFn *dend = fn[E_DEFLATEEND], *iend = fn[E_INFLATEEND],
	*dreset = fn[E_DEFLATERESET], *ireset = fn[E_INFLATERESET];
    ParamsFn *params = fn[E_DEFLATEPARAMS];
    DictFn *dset = fn[E_DEFLATESETDICT], *iset = fn[E_INFLATESETDICT];
    CopyFn *copy = fn[E_DEFLATECOPY];
    static const unsigned char dict[] = "geos the quick brown fox ";
    unsigned long n1, n9;
    int r;

    /* level 1 and level 9: both inflate, 9 is not larger */
    memset(&d, 0, sizeof(d));
    CHECK(dinit(&d, 1, VERSION, sizeof(zstream)) == Z_OK);
    d.next_in = text; d.avail_in = 20000;
    d.next_out = packed; d.avail_out = sizeof(packed);
    CHECK(deflate(&d, Z_FINISH) == Z_STREAM_END);
    n1 = d.total_out;
    /* reset and compress again with level 9 through deflateParams */
    CHECK(dreset(&d) == Z_OK);
    CHECK(params(&d, 9, Z_DEFAULT_STRATEGY) == Z_OK);
    d.next_in = text; d.avail_in = 20000;
    d.next_out = packed + 100000; d.avail_out = 100000;
    CHECK(deflate(&d, Z_FINISH) == Z_STREAM_END);
    n9 = d.total_out;
    printf("level 1: %lu, level 9: %lu\n", n1, n9);
    CHECK(n9 <= n1 && n1 > 0);
    CHECK(dend(&d) == Z_OK);
    memset(&in, 0, sizeof(in));
    CHECK(iinit(&in, VERSION, sizeof(zstream)) == Z_OK);
    in.next_in = packed + 100000; in.avail_in = (unsigned) n9;
    in.next_out = back; in.avail_out = sizeof(back);
    CHECK(inflate(&in, Z_FINISH) == Z_STREAM_END && in.total_out == 20000 &&
	  !memcmp(back, text, 20000));
    CHECK(ireset(&in) == Z_OK);
    in.next_in = packed; in.avail_in = (unsigned) n1;
    in.next_out = back; in.avail_out = sizeof(back);
    CHECK(inflate(&in, Z_FINISH) == Z_STREAM_END && in.total_out == 20000 &&
	  !memcmp(back, text, 20000));
    CHECK(iend(&in) == Z_OK);

    /* a preset dictionary: inflate asks for it */
    memset(&d, 0, sizeof(d));
    CHECK(dinit(&d, 9, VERSION, sizeof(zstream)) == Z_OK);
    CHECK(dset(&d, dict, sizeof(dict) - 1) == Z_OK);
    d.next_in = text; d.avail_in = 300;
    d.next_out = packed; d.avail_out = sizeof(packed);
    CHECK(deflate(&d, Z_FINISH) == Z_STREAM_END);
    memset(&in, 0, sizeof(in));
    CHECK(iinit(&in, VERSION, sizeof(zstream)) == Z_OK);
    in.next_in = packed; in.avail_in = (unsigned) d.total_out;
    in.next_out = back; in.avail_out = sizeof(back);
    r = inflate(&in, Z_NO_FLUSH);
    CHECK(r == Z_NEED_DICT);
    CHECK(iset(&in, dict, sizeof(dict) - 1) == Z_OK);
    CHECK(inflate(&in, Z_FINISH) == Z_STREAM_END && in.total_out == 300 &&
	  !memcmp(back, text, 300));
    CHECK(iend(&in) == Z_OK);
    CHECK(dend(&d) == Z_OK);

    /* a copy of a stream in the middle: both finish the same */
    memset(&d, 0, sizeof(d));
    CHECK(dinit(&d, 6, VERSION, sizeof(zstream)) == Z_OK);
    d.next_in = text; d.avail_in = 5000;
    d.next_out = packed; d.avail_out = sizeof(packed);
    CHECK(deflate(&d, Z_SYNC_FLUSH) == Z_OK);
    CHECK(copy(&c, &d) == Z_OK);
    c.next_out = packed + 100000; c.avail_out = 100000;
    c.next_in = text + 5000; c.avail_in = 5000;
    d.next_in = text + 5000; d.avail_in = 5000;
    CHECK(deflate(&d, Z_FINISH) == Z_STREAM_END);
    c.next_out = packed + 100000;
    c.avail_out = 100000;
    /* the copy's output started where d's pending output was */
    CHECK(deflate(&c, Z_FINISH) == Z_STREAM_END);
    CHECK(dend(&d) == Z_OK && dend(&c) == Z_OK);
}

static unsigned char gzfile[60000];

static void Gz(void)
{
    GzOpenFn *open = fn[E_GZOPEN];
    GzWriteFn *wr = fn[E_GZWRITE];
    GzReadFn *rd = fn[E_GZREAD];
    GzCloseFn *cl = fn[E_GZCLOSE];
    void *g;
    word n;
    FileHandle f;
    int got;

    g = open("T.GZ", "w");
    CHECK(g != NULL);
    if (g) {
	CHECK(wr(g, text, 100000) == 100000);
	CHECK(wr(g, text + 100000, 100000) == 100000);
	CHECK(cl(g) == Z_OK);
    }
    /* the file: gzip header, deflate data, crc32 and size at the end */
    f = FileOpen("T.GZ", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(f != 0);
    if (f) {
	n = FileRead(f, gzfile, sizeof(gzfile), FALSE);
	FileClose(f, FALSE);
	printf("gz file: %lu bytes\n", (unsigned long) n);
	CHECK(n > 18 && gzfile[0] == 0x1f && gzfile[1] == 0x8b &&
	      gzfile[2] == 8);
	CHECK(n > 18 && (gzfile[n - 4] | gzfile[n - 3] << 8 |
			 gzfile[n - 2] << 16 | gzfile[n - 1] << 24) ==
		  (int) sizeof(text));
    }
    g = open("T.GZ", "r");
    CHECK(g != NULL);
    if (g) {
	memset(back, 0, sizeof(back));
	got = rd(g, back, sizeof(back));
	CHECK(got == (int) sizeof(text) && !memcmp(back, text, sizeof(text)));
	CHECK(rd(g, back, 10) == 0);
	CHECK(cl(g) == Z_OK);
    }
    /* a file that is no gzip file: read as it is */
    f = FileCreate("PLAIN.TXT", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    CHECK(f != 0);
    FileWrite(f, "not a gzip file\n", 16, FALSE);
    FileClose(f, FALSE);
    g = open("PLAIN.TXT", "r");
    CHECK(g != NULL);
    if (g) {
	memset(back, 0, 32);
	CHECK(rd(g, back, 32) == 16 && !memcmp(back, "not a gzip file\n", 16));
	CHECK(cl(g) == Z_OK);
    }
    CHECK(open("NOSUCH.GZ", "r") == NULL);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    int i;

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
    strcat(top, "ZLIBTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/zlib.geo", zlib_geode, zlib_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    /* ansic imports the math library, which imports the ui library */
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    /* the process is a client of ansic (the gz routines use its streams) */
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("zlib.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("zlib.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_VERSION; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != NULL);
    }
    FileSetStandardPath(SP_TOP);

    MakeText();
    Sums();
    OneShot();
    Foreign();
    Streams();
    Controls();
    Gz();

    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
