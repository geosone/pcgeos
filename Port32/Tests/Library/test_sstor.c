/*
 * test_sstor.c -- the structured storage library (sstor.lib, Breadbox:
 * OLE2 compound documents, as the Word/Excel files of the 90s), called
 * through its entries (ProcGetLibraryEntry, the order of sstor32.gp) in
 * a booted kernel.  The test makes a compound file by hand (header, FAT,
 * directory, two streams, one in a sub storage), opens it, reads the
 * streams whole and in pieces, seeks (start, relative, end, beyond the
 * end), asks the position and the error, and opens names that are not
 * there or of the wrong type.
 */
#define XLAT		sstor
#define XLAT_TOP	"SSTORTOP"
#define XLAT_VM		"SSTOR.VM"
#include "test_xlatbitmap.h"

enum { E_OPEN, E_CLOSE, E_STGOPEN, E_STGCLOSE, E_STROPEN, E_STRCLONE,
       E_READ, E_SEEK, E_POS, E_ERR, E_STRCLOSE };
enum { ERR_NONE, ERR_NOT_STORAGE, ERR_FORMAT, ERR_FILE, ERR_MEM, ERR_NAME,
       ERR_TYPE, ERR_SEEK };

#define SECT		512
#define FREE		0xFFFFFFFFu
#define END		0xFFFFFFFEu
#define FATSECT		0xFFFFFFFDu
#define DATA_LEN	5000		/* 10 sectors: no mini stream */
#define INNER_LEN	4200		/* 9 sectors */
#define NSECT		(1 + 1 + 10 + 9)

static byte file[(1 + NSECT) * SECT];

static void P16(byte *p, unsigned v) { p[0] = v; p[1] = v >> 8; }
static void P32(byte *p, unsigned v) { P16(p, v); P16(p + 2, v >> 16); }

static byte DataByte(int i) { return (byte) (i * 7 + (i >> 8)); }
static byte InnerByte(int i) { return (byte) (i * 3 + 1); }

/* a directory entry at sector 1 (file offset 2 * SECT) */
static void Dir(int n, const char *name, int type, unsigned left,
		unsigned right, unsigned child, unsigned start, unsigned size)
{
    byte *d = file + 2 * SECT + n * 128;
    int i;

    for (i = 0; name[i]; i++)
	P16(d + i * 2, (byte) name[i]);
    P16(d + 0x40, (i + 1) * 2);
    d[0x42] = type;
    d[0x43] = 1;
    P32(d + 0x44, left);
    P32(d + 0x48, right);
    P32(d + 0x4c, child);
    P32(d + 0x74, start);
    P32(d + 0x78, size);
}

static void MakeStorage(void)
{
    static const byte sig[8] = { 0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a,
				 0xe1 };
    byte *h = file, *fat = file + 1 * SECT;
    int i;

    memcpy(h, sig, 8);
    P16(h + 0x18, 0x3e);
    P16(h + 0x1a, 3);
    P16(h + 0x1c, 0xfffe);
    P16(h + 0x1e, 9);
    P16(h + 0x20, 6);
    P32(h + 0x2c, 1);		/* one FAT sector */
    P32(h + 0x30, 1);		/* the directory starts at sector 1 */
    P32(h + 0x38, 4096);
    P32(h + 0x3c, END);
    P32(h + 0x44, END);
    P32(h + 0x4c, 0);		/* the FAT is sector 0 */
    for (i = 1; i < 109; i++)
	P32(h + 0x4c + i * 4, FREE);
    /* sector n is at file offset (n + 1) * SECT */
    for (i = 0; i < SECT / 4; i++)
	P32(fat + i * 4, FREE);
    P32(fat + 0 * 4, FATSECT);
    P32(fat + 1 * 4, END);
    for (i = 2; i < 12; i++)	/* Data: sectors 2 .. 11 */
	P32(fat + i * 4, i == 11 ? END : (unsigned) i + 1);
    for (i = 12; i < 21; i++)	/* Inner: sectors 12 .. 20 */
	P32(fat + i * 4, i == 20 ? END : (unsigned) i + 1);
    /* the directory is sector 1: file offset 2 * SECT; entries 4 */
    memset(file + 2 * SECT, 0, SECT);
    for (i = 0; i < 4; i++)
	P32(file + 2 * SECT + i * 128 + 0x44, FREE),
	P32(file + 2 * SECT + i * 128 + 0x48, FREE),
	P32(file + 2 * SECT + i * 128 + 0x4c, FREE);
    /* the tree of the root: shorter names first ("Sub" before "Data") */
    Dir(0, "Root Entry", 5, FREE, FREE, 2, END, 0);
    Dir(1, "Data", 2, FREE, FREE, FREE, 2, DATA_LEN);
    Dir(2, "Sub", 1, FREE, 1, 3, 0, 0);
    Dir(3, "Inner", 2, FREE, FREE, FREE, 12, INNER_LEN);
    for (i = 0; i < DATA_LEN; i++)
	file[(2 + 1) * SECT + i] = DataByte(i);
    for (i = 0; i < INNER_LEN; i++)
	file[(12 + 1) * SECT + i] = InnerByte(i);
}

int main(int argc, char **argv)
{
    int (_pascal *open)(FileHandle, MemHandle *, MemHandle *);
    void (_pascal *close)(MemHandle);
    int (_pascal *stgopen)(MemHandle, char *, MemHandle *);
    void (_pascal *stgclose)(MemHandle);
    int (_pascal *stropen)(MemHandle, char *, MemHandle *);
    MemHandle (_pascal *clone)(MemHandle);
    word (_pascal *rd)(MemHandle, void *, word);
    int (_pascal *seek)(MemHandle, dword, byte);
    dword (_pascal *pos)(MemHandle);
    int (_pascal *err)(MemHandle);
    void (_pascal *strclose)(MemHandle);
    FileHandle f;
    MemHandle doc = 0, root = 0, sub = 0, s = 0, s2 = 0;
    word got;
    static byte buf[DATA_LEN + 10];
    int i, bad;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    open = ProcGetLibraryEntry(xlat, E_OPEN);
    close = ProcGetLibraryEntry(xlat, E_CLOSE);
    stgopen = ProcGetLibraryEntry(xlat, E_STGOPEN);
    stgclose = ProcGetLibraryEntry(xlat, E_STGCLOSE);
    stropen = ProcGetLibraryEntry(xlat, E_STROPEN);
    clone = ProcGetLibraryEntry(xlat, E_STRCLONE);
    rd = ProcGetLibraryEntry(xlat, E_READ);
    seek = ProcGetLibraryEntry(xlat, E_SEEK);
    pos = ProcGetLibraryEntry(xlat, E_POS);
    err = ProcGetLibraryEntry(xlat, E_ERR);
    strclose = ProcGetLibraryEntry(xlat, E_STRCLOSE);
    CHECK(open && close && stgopen && stgclose && stropen && clone && rd &&
	  seek && pos && err && strclose);
    if (!open || fails)
	return XlatDone();

    /* a file that is not a storage */
    f = MakeFile("PLAIN.DOC", (const byte *) "not a compound file at all",
		 26);
    CHECK(open(f, &doc, &root) == ERR_NOT_STORAGE || doc == 0);
    FileClose(f, FALSE);

    MakeStorage();
    f = MakeFile("TEST.DOC", file, sizeof(file));
    CHECK(open(f, &doc, &root) == ERR_NONE && doc != 0 && root != 0);

    /* the stream Data of the root */
    CHECK(stropen(root, "Data", &s) == ERR_NONE && s != 0);
    memset(buf, 0, sizeof(buf));
    got = rd(s, buf, DATA_LEN + 10);
    CHECK(got == DATA_LEN);
    for (bad = 0, i = 0; i < DATA_LEN; i++)
	bad += buf[i] != DataByte(i);
    CHECK(bad == 0);
    CHECK(pos(s) == DATA_LEN);
    /* at the end: nothing more */
    CHECK(rd(s, buf, 10) == 0);

    /* seeks */
    CHECK(seek(s, 1000, 0) == ERR_NONE && pos(s) == 1000);
    CHECK(rd(s, buf, 100) == 100 && buf[0] == DataByte(1000) &&
	  buf[99] == DataByte(1099) && pos(s) == 1100);
    CHECK(seek(s, 400, 1) == ERR_NONE && pos(s) == 1500);
    CHECK(rd(s, buf, 3) == 3 && buf[0] == DataByte(1500));
    CHECK(seek(s, 0, 2) == ERR_NONE && pos(s) == DATA_LEN);
    CHECK(seek(s, DATA_LEN + 100, 0) == ERR_SEEK);
    CHECK(err(s) == ERR_SEEK || err(s) == ERR_NONE);

    /* a clone has a pointer of its own */
    s2 = clone(s);
    CHECK(s2 != 0);
    if (s2) {
	CHECK(seek(s2, 17, 0) == ERR_NONE && pos(s2) == 17);
	CHECK(rd(s2, buf, 4) == 4 && buf[0] == DataByte(17));
	strclose(s2);
    }
    strclose(s);

    /* the sub storage and its stream; names and types */
    CHECK(stgopen(root, "Sub", &sub) == ERR_NONE && sub != 0);
    s = 0;
    CHECK(stropen(sub, "Inner", &s) == ERR_NONE && s != 0);
    got = rd(s, buf, INNER_LEN);
    CHECK(got == INNER_LEN);
    for (bad = 0, i = 0; i < INNER_LEN; i++)
	bad += buf[i] != InnerByte(i);
    CHECK(bad == 0);
    strclose(s);
    stgclose(sub);
    s = 0;
    CHECK(stropen(root, "Nothing", &s) == ERR_NAME);
    CHECK(stropen(root, "Sub", &s) == ERR_TYPE);
    CHECK(stgopen(root, "Data", &sub) == ERR_TYPE);

    close(doc);
    FileClose(f, FALSE);
    return XlatDone();
}
