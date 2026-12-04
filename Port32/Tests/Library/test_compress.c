/*
 * test_compress.c -- the compression library (Library/Compress,
 * compress.geo) in the C kernel: CompressDecompress, entry 0 of the
 * library as the help controller and GeoWrite take it.
 *   - a buffer compressed to a buffer and back, as text (CLF_MOSTLY_ASCII)
 *     and as binary, the result smaller than the text; the same data
 *     compressed twice gives the same bytes; the entry under the asm's
 *     name (COMPRESSDECOMPRESS) is the same routine;
 *   - a file compressed to a file (from its position, to its position),
 *     decompressed to a buffer; a buffer to a file, the file back to a
 *     file;
 *   - data of the PKWARE Data Compression Library made by another
 *     implementation (the example of zlib's contrib/blast, binary, a
 *     dictionary of 1024 bytes) decompressed;
 *   - a buffer of almost 64K (the size is a word) and one byte;
 *   - two threads compressing at once (the asm let one at a time in).
 *
 * Data compressed by the 16-bit library is not checked here: it would
 * have to come from the 16-bit GEOS itself (QEMU), and the repository has
 * no such sample.  The format is PKWARE's (implode.c and explode.c are
 * the C of both builds).
 */
#include "kernelC.h"
#include "ghal.h"
#include <compress.h>
#include <file.h>
#include <heap.h>
#include <thread.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char compress_geode[];
extern const unsigned long compress_geode_size;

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

typedef word CDRoutine(CompLibFlags flags, FileHandle sourceFileHandle,
		       void *sourceBuffer, word sourceBufferSize,
		       FileHandle destFileHandle, void *destBuffer);
static CDRoutine *cd;
static GeodeHandle lib;

#define BUF_TO_BUF	(CLF_SOURCE_IS_BUFFER | CLF_DEST_IS_BUFFER)

/* text: sentences of a few words, in a varying order */
static void MakeText(char *t, unsigned n)
{
    static const char *const w[] = {
	"the ", "help ", "file ", "compressed ", "with ", "PKWARE ",
	"library ", "GEOS ", "text, ", "page ", "link ", "context. ",
	"\r", "first aid ", "chapter ", "article "
    };
    unsigned i = 0, r = 12345;

    while (i < n) {
	const char *s;
	unsigned l;

	r = r * 1103515245u + 12345u;
	s = w[(r >> 16) % 16];
	l = (unsigned) strlen(s);
	if (l > n - i)
	    l = n - i;
	memcpy(t + i, s, l);
	i += l;
    }
}

/* binary: bytes of a simple generator, with runs */
static void MakeBinary(unsigned char *b, unsigned n)
{
    unsigned i, r = 777;

    for (i = 0; i < n; i++) {
	r = r * 1103515245u + 12345u;
	b[i] = (i & 0x100) ? (unsigned char) (i >> 3) : (unsigned char) (r >> 24);
    }
}

static void RoundTrip(const char *what, CompLibFlags ascii,
		      const void *src, unsigned n, Boolean smaller)
{
    unsigned char *c = malloc(n + n / 2 + 64), *d = malloc(n + 16);
    word cn, dn;

    cn = cd(BUF_TO_BUF | ascii, 0, (void *) src, (word) n, 0, c);
    CHECK(cn != 0);
    if (smaller)
	CHECK(cn < n);
    memset(d, 0xee, n + 16);
    dn = cd(BUF_TO_BUF | CLF_DECOMPRESS | ascii, 0, c, cn, 0, d);
    CHECK(dn == n);
    CHECK(!memcmp(d, src, n));
    CHECK(d[n] == 0xee);
    printf("%s: %u bytes, compressed %u, back %u\n", what, n, cn, dn);
    free(c);
    free(d);
}

static void Buffers(void)
{
    static char text[20000];
    static unsigned char bin[20000], c1[30000], c2[30000];
    word n1, n2;
    CDRoutine *asmName = (CDRoutine *) ProcGetLibraryEntry(lib, 1);

    MakeText(text, sizeof(text));
    MakeBinary(bin, sizeof(bin));
    RoundTrip("text as text", CLF_MOSTLY_ASCII, text, sizeof(text), TRUE);
    RoundTrip("text as binary", 0, text, sizeof(text), TRUE);
    RoundTrip("binary as binary", 0, bin, sizeof(bin), FALSE);
    RoundTrip("one byte", 0, "x", 1, FALSE);
    /* the same twice; the asm's name */
    CHECK(asmName == cd);
    n1 = cd(BUF_TO_BUF | CLF_MOSTLY_ASCII, 0, text, sizeof(text), 0, c1);
    n2 = asmName(BUF_TO_BUF | CLF_MOSTLY_ASCII, 0, text, sizeof(text), 0,
		 c2);
    CHECK(n1 != 0 && n1 == n2 && !memcmp(c1, c2, n1));
}

/* the example of zlib's contrib/blast (blast.c): binary, a dictionary of
 * 1024 bytes, "AIAIAIAIAIAIA" */
static void Foreign(void)
{
    static unsigned char in[] = {
	0x00, 0x04, 0x82, 0x24, 0x25, 0x8f, 0x80, 0x7f
    };
    char out[32];
    word n;

    memset(out, 0, sizeof(out));
    n = cd(BUF_TO_BUF | CLF_DECOMPRESS, 0, in, sizeof(in), 0, out);
    printf("blast example: %u bytes \"%s\"\n", n, out);
    CHECK(n == 13 && !memcmp(out, "AIAIAIAIAIAIA", 13));
}

static FileHandle Create(const char *name)
{
    FileHandle fh = FileCreate(name, FILE_CREATE_TRUNCATE | FCF_NATIVE |
			       FILE_ACCESS_RW | FILE_DENY_NONE, 0);

    CHECK(fh != 0);
    return fh;
}

static void Files(void)
{
    static char text[30000], back[30000 + 16];
    FileHandle src, cmp, out;
    word cn, dn;
    dword size;

    MakeText(text, sizeof(text));
    FileSetStandardPath(SP_TOP);
    /* file to file: the source from its position (after 100 bytes) */
    src = Create("CMPSRC");
    CHECK(FileWrite(src, "0123456789", 10, FALSE) == 10);
    CHECK(FileWrite(src, text, sizeof(text), FALSE) == sizeof(text));
    (void) FilePos(src, 10, FILE_POS_START);
    cmp = Create("CMPDATA");
    CHECK(FileWrite(cmp, "HEAD", 4, FALSE) == 4);
    cn = cd(CLF_MOSTLY_ASCII, src, NULL, 0, cmp, NULL);
    size = FileSize(cmp);
    printf("file to file: %u bytes written, file %lu\n", cn,
	   (unsigned long) size);
    CHECK(cn != 0 && cn < sizeof(text) && size == 4u + cn);
    /* the compressed file (after its 4 bytes) to a buffer */
    (void) FilePos(cmp, 4, FILE_POS_START);
    memset(back, 0, sizeof(back));
    dn = cd(CLF_DEST_IS_BUFFER | CLF_DECOMPRESS | CLF_MOSTLY_ASCII, cmp,
	    NULL, 0, 0, back);
    CHECK(dn == sizeof(text) && !memcmp(back, text, sizeof(text)));
    (void) FileClose(src, FALSE);
    (void) FileClose(cmp, FALSE);
    /* a buffer to a file; the file to a file; that file read back */
    cmp = Create("CMPDATA2");
    cn = cd(CLF_SOURCE_IS_BUFFER, 0, text, sizeof(text), cmp, NULL);
    CHECK(cn != 0 && FileSize(cmp) == cn);
    (void) FilePos(cmp, 0, FILE_POS_START);
    out = Create("CMPOUT");
    dn = cd(CLF_DECOMPRESS, cmp, NULL, 0, out, NULL);
    CHECK(dn == sizeof(text) && FileSize(out) == sizeof(text));
    (void) FilePos(out, 0, FILE_POS_START);
    memset(back, 0, sizeof(back));
    CHECK(FileRead(out, back, sizeof(text), FALSE) == sizeof(text));
    CHECK(!memcmp(back, text, sizeof(text)));
    printf("buffer to file to file: %u, %u\n", cn, dn);
    (void) FileClose(cmp, FALSE);
    (void) FileClose(out, FALSE);
    (void) FileDelete("CMPSRC");
    (void) FileDelete("CMPDATA");
    (void) FileDelete("CMPDATA2");
    (void) FileDelete("CMPOUT");
}

static void Large(void)
{
    unsigned n = 0xfff0;
    char *t = malloc(n);

    MakeText(t, n);
    RoundTrip("almost 64K", CLF_MOSTLY_ASCII, t, n, TRUE);
    free(t);
}

/* two threads at once: each its own data, each checks its own result */
static volatile int threadOK[2], threadDone[2];

static word Worker(word which)
{
    unsigned n = 12000 + 1000 * which, i;
    char *t = malloc(n), *c = malloc(n + n / 2 + 64), *d = malloc(n);
    int ok = 1;

    MakeText(t, n);
    if (which)
	for (i = 0; i < n; i++)
	    t[i] = (char) (t[i] ^ 0x20);
    for (i = 0; i < 5 && ok; i++) {
	word cn = cd(BUF_TO_BUF | CLF_MOSTLY_ASCII, 0, t, (word) n, 0, c);
	word dn = cd(BUF_TO_BUF | CLF_DECOMPRESS | CLF_MOSTLY_ASCII, 0, c,
		     cn, 0, d);

	ok = cn && dn == n && !memcmp(d, t, n);
    }
    free(t);
    free(c);
    free(d);
    threadOK[which] = ok;
    threadDone[which] = 1;
    return 0;
}

static void Threads(void)
{
    int i;

    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, Worker, 2048,
		       lib) != 0);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 1, Worker, 2048,
		       lib) != 0);
    for (i = 0; i < 600 && !(threadDone[0] && threadDone[1]); i++)
	TimerSleep(1);
    printf("two threads: %d %d\n", threadOK[0], threadOK[1]);
    CHECK(threadDone[0] && threadDone[1] && threadOK[0] && threadOK[1]);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;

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
    strcat(top, "GCMTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("compress.geo", COMPRESS_PROTO_MAJOR,
			  COMPRESS_PROTO_MINOR, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("compress.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    cd = (CDRoutine *) ProcGetLibraryEntry(lib, 0);
    CHECK(cd != NULL);

    Buffers();
    Foreign();
    Files();
    Large();
    Threads();

    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
