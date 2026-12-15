/*
 * test_minizip.c -- the ZIP library (Library/Breadbox/MiniZip,
 * minizip.geo) over zlib, called through its entries (the order of
 * minizip32.gp):
 *   - an archive written with ZipCreateNewZipDesc, ZipOpenNewFileInZip,
 *     ZipWriteInFileInZip, ZipCloseFileInZip, ZipWritePathToZip and
 *     ZipCloseArchive: a deflated text, a stored file with extra fields
 *     and a comment, a directory, the global comment; a file whose
 *     writing is cancelled is not in it;
 *   - the archive read back: UnzInitUnzDesc, the global info and
 *     comment, GoToFirst/Next through all entries, their sizes, methods,
 *     CRCs and names, the data read in pieces (UnzTell, UnzEof), the
 *     extra fields, UnzLocateFile with and without case, the places of
 *     UnzGetGoToAtInfo and UnzGoToFileAt, a CRC error found;
 *   - the headers are packed as the ZIP format has them: the sizes of
 *     the entries in the file, which the test reads itself.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* unzip.h and zip.h on this host's types */
typedef struct {
    unsigned tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
} tm_unz;
typedef struct {
    unsigned long number_entry, size_comment;
} unz_global_info;
typedef struct {
    unsigned long version, version_needed, flag, compression_method, dosDate,
	crc, compressed_size, uncompressed_size, size_filename,
	size_file_extra, size_file_comment, disk_num_start, internal_fa,
	external_fa;
    tm_unz tmu_date;
} unz_file_info;
typedef struct {
    unsigned currentPosInCentralDir, currentFileNumber;	/* dwords */
    unsigned char currentFileOk;
} QuickLocateParams;
typedef struct {
    unsigned fDaT;			/* a dword */
    unsigned long internal_fa, external_fa;
} zip_fileinfo;

#define UNZ_OK			0
#define UNZ_END_OF_LIST_OF_FILE	(-100)
#define ZIP_OK			0
#define Z_DEFLATED		8
#define Z_DEFAULT_COMPRESSION	(-1)

extern const unsigned char minizip_geode[], zlib_geode[], ansic_geode[],
    math_geode[], ui_geode[];
extern const unsigned long minizip_geode_size, zlib_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size;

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

enum { U_INIT, U_DESTROY, U_GLOBALINFO, U_FILEINFO, U_FIRST, U_NEXT, U_OPEN,
       U_READ, U_TELL, U_EOF, U_CLOSE, U_GLOBALCOMMENT, U_NAMECOMPARE,
       U_LOCATE, U_EXTRA, U_GOTOATINFO, U_GOTOFILEAT, Z_CREATE, Z_OPENFILE,
       Z_WRITE, Z_CLOSEFILE, Z_CLOSEARCHIVE, Z_OPENFORZIP, Z_FULLPATH,
       Z_WRITEFILE, Z_WRITEPATH, Z_FILEINFO, Z_FDAT2DOS, U_DOS2FDAT,
       U_SETFILE, Z_CANCEL, NENTRIES };

static GeodeHandle lib;
static void *fn[NENTRIES];

typedef int UInitFn(FileHandle, MemHandle *);
typedef int HFn(MemHandle);
typedef int GlobalInfoFn(MemHandle, unz_global_info *);
typedef int FileInfoFn(MemHandle, unz_file_info *, char *, unsigned long,
		       void *, unsigned long, char *, unsigned long);
typedef int ReadFn(MemHandle, void *, unsigned);
typedef long TellFn(MemHandle);
typedef int CommentFn(MemHandle, char *, unsigned long);
typedef int CmpFn(const char *, const char *, int);
typedef int LocateFn(MemHandle, const char *, int);
typedef int ExtraFn(MemHandle, void *, unsigned);
typedef int QuickFn(MemHandle, QuickLocateParams *);
typedef MemHandle ZCreateFn(FileHandle, unsigned char);
typedef int ZOpenFn(MemHandle, const char *, const zip_fileinfo *,
		    const void *, unsigned, const void *, unsigned,
		    const char *, int, int);
typedef int ZWriteFn(MemHandle, const void *, unsigned);
typedef int ZCloseArchiveFn(MemHandle, int *, const char *, unsigned char);
typedef int ZPathFn(MemHandle, char *, zip_fileinfo *);
typedef void ZFdatFn(unsigned, unsigned *);
typedef void UFdatFn(unsigned, unsigned long *);

static unsigned long Crc32(const unsigned char *p, unsigned long n)
{
    static unsigned long table[256];
    unsigned long c = 0xFFFFFFFFUL;
    int i, k;

    if (!table[1])
	for (i = 0; i < 256; i++) {
	    unsigned long v = i;

	    for (k = 0; k < 8; k++)
		v = v & 1 ? 0xEDB88320UL ^ (v >> 1) : v >> 1;
	    table[i] = v;
	}
    while (n--)
	c = table[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFUL;
}

static unsigned long Seed = 777;
static unsigned Rand(void)
{
    Seed = Seed * 1103515245 + 12345;
    return (unsigned) (Seed >> 16) & 0x7fff;
}

#define TEXTSIZE 40000
#define BINSIZE  3000
static unsigned char text[TEXTSIZE], bin[BINSIZE], back[TEXTSIZE + 100];
static unsigned char zipfile[60000];
static word zipSize;

static void MakeData(void)
{
    static const char *w[] = { "zip ", "file ", "of ", "geos ", "the ",
	"archive\n", "entry ", "data " };
    int n = 0, i;

    while (n < TEXTSIZE - 10) {
	const char *s = w[Rand() % 8];

	while (*s && n < TEXTSIZE)
	    text[n++] = *s++;
    }
    while (n < TEXTSIZE)
	text[n++] = ' ';
    for (i = 0; i < BINSIZE; i++)
	bin[i] = (unsigned char) Rand();
}

static const unsigned char extraLocal[] = { 0x99, 0x99, 4, 0, 'l', 'o', 'c', 'l' };
static const unsigned char extraGlobal[] = { 0x88, 0x88, 4, 0, 'g', 'l', 'o', 'b' };

static void Write(void)
{
    ZCreateFn *create = fn[Z_CREATE];
    ZOpenFn *open = fn[Z_OPENFILE];
    ZWriteFn *wr = fn[Z_WRITE];
    HFn *closeFile = fn[Z_CLOSEFILE], *cancel = fn[Z_CANCEL];
    ZCloseArchiveFn *closeArchive = fn[Z_CLOSEARCHIVE];
    ZPathFn *path = fn[Z_WRITEPATH];
    ZFdatFn *fdat = fn[Z_FDAT2DOS];
    zip_fileinfo zfi;
    FileHandle f;
    MemHandle zd;
    int count = 0, i;
    unsigned dos = 0;

    f = FileCreate("T.ZIP", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
			    FILE_DENY_NONE, 0);
    CHECK(f != 0);
    zd = create(f, 0);
    CHECK(zd != 0);
    memset(&zfi, 0, sizeof(zfi));
    zfi.fDaT = 0x6DAF58B1U;	/* the time (high word) and the date (low): 2024-05-17 13:45:30 */
    fdat(zfi.fDaT, &dos);
    printf("dos date of %08x: %08x\n", zfi.fDaT, dos);

    /* a deflated text, in pieces */
    CHECK(open(zd, "a.txt", &zfi, NULL, 0, NULL, 0, NULL, Z_DEFLATED,
	       Z_DEFAULT_COMPRESSION) == ZIP_OK);
    for (i = 0; i < TEXTSIZE; i += 1500)
	CHECK(wr(zd, text + i, TEXTSIZE - i > 1500 ? 1500 : TEXTSIZE - i) ==
	      ZIP_OK);
    CHECK(closeFile(zd) == ZIP_OK);

    /* a stored file in a directory, with extra fields and a comment */
    zfi.external_fa = 0x20;
    CHECK(open(zd, "dir/b.bin", &zfi, extraLocal, sizeof(extraLocal),
	       extraGlobal, sizeof(extraGlobal), "a comment", 0, 0) == ZIP_OK);
    CHECK(wr(zd, bin, BINSIZE) == ZIP_OK);
    CHECK(closeFile(zd) == ZIP_OK);

    /* a file cancelled: not in the archive */
    CHECK(open(zd, "gone.txt", &zfi, NULL, 0, NULL, 0, NULL, Z_DEFLATED, 6) ==
	  ZIP_OK);
    CHECK(wr(zd, text, 5000) == ZIP_OK);
    CHECK(cancel(zd) == ZIP_OK);

    /* a directory */
    zfi.external_fa = 0x10;
    CHECK(path(zd, "dir/sub/", &zfi) == ZIP_OK);

    /* an empty file */
    zfi.external_fa = 0x20;
    CHECK(open(zd, "empty", &zfi, NULL, 0, NULL, 0, NULL, 0, 0) == ZIP_OK);
    CHECK(closeFile(zd) == ZIP_OK);

    CHECK(closeArchive(zd, &count, "the global comment", 0) == ZIP_OK);
    CHECK(count == 4);
    zipSize = FileSize(f) > sizeof(zipfile) ? 0 : (word) FileSize(f);
    FilePos(f, 0, FILE_POS_START);
    CHECK(FileRead(f, zipfile, sizeof(zipfile), FALSE) == zipSize);
    FileClose(f, FALSE);
    printf("archive: %u bytes\n", zipSize);
}

static unsigned Le16(const unsigned char *p) { return p[0] | p[1] << 8; }
static unsigned long Le32(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned long) p[3] << 24;
}

/* the file as the ZIP format has it: the end of central directory, the
 * central headers and the local headers at their places */
static void Format(void)
{
    const unsigned char *e = zipfile + zipSize - 22 - 18;
    unsigned long cdSize, cdOff, off;
    int i, n;

    CHECK(Le32(e) == 0x06054b50UL);
    CHECK(Le16(e + 8) == 4 && Le16(e + 10) == 4 && Le16(e + 20) == 18);
    cdSize = Le32(e + 12);
    cdOff = Le32(e + 16);
    CHECK(cdOff + cdSize == (unsigned long) (e - zipfile));
    CHECK(!memcmp(e + 22, "the global comment", 18));
    off = cdOff;
    for (i = 0; i < 4; i++) {
	const unsigned char *c = zipfile + off;
	unsigned long lh = Le32(c + 42);

	CHECK(Le32(c) == 0x02014b50UL);
	CHECK(Le32(zipfile + lh) == 0x04034b50UL);
	n = Le16(c + 28);
	CHECK(Le16(zipfile + lh + 26) == (unsigned) n);	/* name length */
	CHECK(!memcmp(zipfile + lh + 30, c + 46, n));
	off += 46 + n + Le16(c + 30) + Le16(c + 32);
    }
    CHECK(off == cdOff + cdSize);
    /* the first file's central header: deflated, its CRC and sizes */
    CHECK(Le16(zipfile + cdOff + 10) == 8);
    CHECK(Le32(zipfile + cdOff + 16) == Crc32(text, TEXTSIZE));
    CHECK(Le32(zipfile + cdOff + 24) == TEXTSIZE);
    CHECK(Le32(zipfile + cdOff + 20) < TEXTSIZE / 2);
}

typedef struct {
    char name[40];
    unsigned long csize, usize, method, crc;
    int isDir;
} Entry;
static Entry entries[8];

static void Read(void)
{
    UInitFn *init = fn[U_INIT];
    HFn *destroy = fn[U_DESTROY], *first = fn[U_FIRST], *next = fn[U_NEXT],
	*open = fn[U_OPEN], *close = fn[U_CLOSE], *eof = fn[U_EOF];
    GlobalInfoFn *ginfo = fn[U_GLOBALINFO];
    FileInfoFn *finfo = fn[U_FILEINFO];
    ReadFn *rd = fn[U_READ];
    TellFn *tell = fn[U_TELL];
    CommentFn *gcom = fn[U_GLOBALCOMMENT];
    CmpFn *cmp = fn[U_NAMECOMPARE];
    LocateFn *locate = fn[U_LOCATE];
    ExtraFn *extra = fn[U_EXTRA];
    QuickFn *at = fn[U_GOTOATINFO], *goat = fn[U_GOTOFILEAT];
    FileHandle f;
    MemHandle mh = 0;
    unz_global_info gi;
    unz_file_info fi;
    char comment[40], name[60], cm[40];
    unsigned char ex[40];
    int n = 0, r, got;
    QuickLocateParams q;
    unsigned long total;

    f = FileOpen("T.ZIP", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(f != 0);
    CHECK(init(f, &mh) == UNZ_OK && mh != 0);
    CHECK(ginfo(mh, &gi) == UNZ_OK && gi.number_entry == 4 &&
	  gi.size_comment == 18);
    memset(comment, 0, sizeof(comment));
    CHECK(gcom(mh, comment, sizeof(comment)) >= 0);
    CHECK(!strcmp(comment, "the global comment"));

    /* all entries */
    for (r = first(mh); r == UNZ_OK; r = next(mh)) {
	memset(&fi, 0, sizeof(fi));
	memset(cm, 0, sizeof(cm));
	CHECK(finfo(mh, &fi, name, sizeof(name), ex, sizeof(ex), cm,
		    sizeof(cm)) == UNZ_OK);
	if (n < 8) {
	    strcpy(entries[n].name, name);
	    entries[n].csize = fi.compressed_size;
	    entries[n].usize = fi.uncompressed_size;
	    entries[n].method = fi.compression_method;
	    entries[n].crc = fi.crc;
	}
	if (!strcmp(name, "dir/b.bin")) {
	    CHECK(!strcmp(cm, "a comment"));
	    CHECK(fi.size_file_extra == sizeof(extraGlobal) &&
		  !memcmp(ex, extraGlobal, sizeof(extraGlobal)));
	    CHECK(fi.external_fa == 0x20);
	}
	if (!strcmp(name, "a.txt")) {
	    printf("dosDate %08lx: %u-%02u-%02u %02u:%02u:%02u\n", fi.dosDate,
		   fi.tmu_date.tm_year, fi.tmu_date.tm_mon + 1,
		   fi.tmu_date.tm_mday, fi.tmu_date.tm_hour,
		   fi.tmu_date.tm_min, fi.tmu_date.tm_sec);
	}
	n++;
    }
    CHECK(r == UNZ_END_OF_LIST_OF_FILE && n == 4);
    CHECK(!strcmp(entries[0].name, "a.txt") && entries[0].method == 8 &&
	  entries[0].usize == TEXTSIZE && entries[0].csize < TEXTSIZE / 2 &&
	  entries[0].crc == Crc32(text, TEXTSIZE));
    CHECK(!strcmp(entries[1].name, "dir/b.bin") && entries[1].method == 0 &&
	  entries[1].usize == BINSIZE && entries[1].csize == BINSIZE &&
	  entries[1].crc == Crc32(bin, BINSIZE));
    CHECK(!strcmp(entries[2].name, "dir/sub/") && entries[2].usize == 0);
    CHECK(!strcmp(entries[3].name, "empty") && entries[3].usize == 0);

    /* the data of the deflated text, in pieces of 700 */
    CHECK(first(mh) == UNZ_OK && open(mh) == UNZ_OK);
    total = 0;
    while (!eof(mh)) {
	got = rd(mh, back + total, 700);
	CHECK(got >= 0);
	if (got <= 0)
	    break;
	total += got;
	CHECK(tell(mh) == (long) total);
    }
    CHECK(total == TEXTSIZE && !memcmp(back, text, TEXTSIZE));
    CHECK(eof(mh) != 0);
    CHECK(close(mh) == UNZ_OK);

    /* locate: the stored file, case and no case; the extra field */
    CHECK(locate(mh, "dir/b.bin", 1) == UNZ_OK);
    CHECK(locate(mh, "DIR/B.BIN", 1) != UNZ_OK);
    CHECK(locate(mh, "DIR/B.BIN", 2) == UNZ_OK);
    CHECK(locate(mh, "nothing", 2) != UNZ_OK);
    CHECK(cmp("abc", "ABC", 1) != 0 && cmp("abc", "ABC", 2) == 0);
    CHECK(locate(mh, "dir/b.bin", 1) == UNZ_OK);
    CHECK(at(mh, &q) != 0);
    CHECK(open(mh) == UNZ_OK);
    memset(ex, 0, sizeof(ex));
    CHECK(extra(mh, ex, sizeof(ex)) == (int) sizeof(extraLocal) &&
	  !memcmp(ex, extraLocal, sizeof(extraLocal)));
    memset(back, 0, BINSIZE);
    CHECK(rd(mh, back, BINSIZE) == BINSIZE && !memcmp(back, bin, BINSIZE));
    CHECK(close(mh) == UNZ_OK);

    /* the saved place: the first file, then back to the stored one */
    CHECK(first(mh) == UNZ_OK);
    CHECK(goat(mh, &q) == UNZ_OK);
    CHECK(finfo(mh, &fi, name, sizeof(name), NULL, 0, NULL, 0) == UNZ_OK &&
	  !strcmp(name, "dir/b.bin"));

    CHECK(destroy(mh) == UNZ_OK);
    FileClose(f, FALSE);

    /* a damaged byte of the stored data: the CRC error at the end */
    {
	FileHandle g = FileCreate("BAD.ZIP", FILE_CREATE_TRUNCATE |
				  FILE_ACCESS_RW | FILE_DENY_NONE, 0);
	unsigned char *zb = malloc(zipSize);
	unsigned long lh;
	const unsigned char *e = zipfile + zipSize - 22 - 18;
	const unsigned char *c = zipfile + Le32(e + 16);

	/* the second central header, at the end of the first */
	c += 46 + Le16(c + 28) + Le16(c + 30) + Le16(c + 32);
	lh = Le32(c + 42);
	memcpy(zb, zipfile, zipSize);
	zb[lh + 30 + Le16(zipfile + lh + 26) + Le16(zipfile + lh + 28) + 100] ^= 0x40;
	FileWrite(g, zb, zipSize, FALSE);
	FilePos(g, 0, FILE_POS_START);
	free(zb);
	mh = 0;
	CHECK(init(g, &mh) == UNZ_OK);
	CHECK(locate(mh, "dir/b.bin", 1) == UNZ_OK && open(mh) == UNZ_OK);
	got = rd(mh, back, BINSIZE);
	CHECK(got == BINSIZE);
	CHECK(close(mh) != UNZ_OK);	/* UNZ_CRCERROR */
	CHECK(destroy(mh) == UNZ_OK);
	FileClose(g, FALSE);
    }

    /* a file that is no ZIP file */
    {
	FileHandle g = FileCreate("NOZIP", FILE_CREATE_TRUNCATE |
				  FILE_ACCESS_RW | FILE_DENY_NONE, 0);

	FileWrite(g, text, 500, FALSE);
	FilePos(g, 0, FILE_POS_START);
	mh = 0;
	CHECK(init(g, &mh) != UNZ_OK);
	FileClose(g, FALSE);
    }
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
    strcat(top, "MZIPTOP");
    ghal_fs_mkdir(top);
    Put("USERDATA", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/minizip.geo", minizip_geode, minizip_geode_size);
    Put("SYSTEM/zlib.geo", zlib_geode, zlib_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    /* ansic imports the math library, which imports the ui library */
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    /* the process is a client of ansic */
    HandleModifyOwner(KernelThisThread(), GeodeUseLibrary("ansic.geo", 0, 0, &e));
    lib = GeodeUseLibrary("minizip.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("minizip.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < NENTRIES; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != NULL);
    }
    FileSetStandardPath(SP_TOP);

    MakeData();
    Write();
    Format();
    Read();

    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
