/*
 * test_dirlist.c -- the directory list support library (dirlist.lib,
 * Breadbox), called through its entries (ProcGetLibraryEntry, the order
 * of dirlist32.gp) in a booted kernel:
 *   - the index array of directories (a huge array in a VM file): paths
 *     created with their parents, found again, files entered with their
 *     sizes added up the parent chain, the entries read back by number;
 *   - the file name helpers and the icon types of DOS extensions.
 */
#define XLAT		dirlist
#define XLAT_TOP	"DIRLTOP"
#define XLAT_VM		"DIRLIST.VM"
#include "test_xlatbitmap.h"

enum { E_CREATEPATH = 1, E_CREATENEWPATH, E_EXISTPATH, E_FINDPARENT,
       E_CREATEFILE, E_APPENDFILE, E_APPENDSUBDIR, E_INCSIZE, E_LOCKENTRY,
       E_ENUMSUBDIR, E_EXTENUM, E_ENUMDF, E_DOSICON, E_ICON, E_ICONOPTR,
       E_WRITEICON, E_CURDIR, E_PARSENAME };

enum { ET_PARENT = 1, ET_FILE, ET_DIR };
enum { DOC = 3, PICTURE = 4, ARCHIVE = 5, ARCHIVE_FOLDER = 6, EXEC = 7,
       GEOS_DOC = 8, GEOS_EXEC = 9 };
#define F_EXEC		1
#define F_PICTURE	2
#define F_ARCHIVE	4
#define F_GEOS		8
#define F_ZIP2FOLDER	0x100

typedef struct {
    dword parentLink, fileSizeAtLevel;
    word filesAtLevel, fileCount, fileMaxCount, dirCount, dirMaxCount,
	pathLen, fileArrayOffset, dirArrayOffset;
    dword extraBlock, reserved1, reserved2;
    word fileHiddenCount;
    word treeExpanded;
    char pathName[200];
} __attribute__((packed)) IndexHeader;

#define NO_PARENT	0xffffffffu

int main(int argc, char **argv)
{
    dword (_pascal *create)(VMFileHandle, VMBlockHandle, char *);
    byte (_pascal *exist)(VMFileHandle, VMBlockHandle, char *, dword *);
    void (_pascal *file)(VMFileHandle, VMBlockHandle, char *, dword, dword);
    int (_pascal *lock)(VMFileHandle, VMBlockHandle, VMBlockHandle, dword,
			dword, void **, dword *);
    int (_pascal *dosicon)(char *, word);
    word (_pascal *parse)(char **);
    VMBlockHandle idx, ent;
    dword a, b, c, d, i, j, locked;
    IndexHeader *h;
    void *p;
    char *name;
    int t;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    create = ProcGetLibraryEntry(xlat, E_CREATEPATH);
    exist = ProcGetLibraryEntry(xlat, E_EXISTPATH);
    file = ProcGetLibraryEntry(xlat, E_CREATEFILE);
    lock = ProcGetLibraryEntry(xlat, E_LOCKENTRY);
    dosicon = ProcGetLibraryEntry(xlat, E_DOSICON);
    parse = ProcGetLibraryEntry(xlat, E_PARSENAME);
    CHECK(create && exist && file && lock && dosicon && parse);
    if (fails)
	return XlatDone();

    /* the index array */
    idx = HugeArrayCreate(vm, 0, 0);
    ent = HugeArrayCreate(vm, 0, 0);
    CHECK(idx && ent);
    a = create(vm, idx, "\\GAMES");
    b = create(vm, idx, "\\GAMES\\CARDS");
    CHECK(a != b);
    CHECK(create(vm, idx, "\\GAMES\\CARDS") == b);	/* found, not made */
    c = create(vm, idx, "\\GAMES\\CHESS");
    d = create(vm, idx, "\\DOCS");
    CHECK(exist(vm, idx, "\\GAMES\\CHESS", &i) && i == c);
    CHECK(!exist(vm, idx, "\\NOPE", &i));
    /* the parents are made too */
    CHECK(exist(vm, idx, "", &i));
    t = HugeArrayGetCount(vm, idx);
    printf("%d path entries\n", t);
    CHECK(t >= 5);

    /* parent links and the sub directory lists */
    HugeArrayLock(vm, idx, b, (void **) &h, (word *) &t);
    CHECK(h->parentLink == a);
    CHECK(strcmp(h->pathName, "\\GAMES\\CARDS") == 0 && h->pathLen == 12);
    HugeArrayUnlock(h);
    HugeArrayLock(vm, idx, a, (void **) &h, (word *) &t);
    CHECK(h->dirCount == 2);
    HugeArrayUnlock(h);

    /* a file: its size is added to the path and its parents */
    file(vm, idx, "\\GAMES\\CARDS", 0, 1000);
    file(vm, idx, "\\GAMES\\CARDS", 1, 500);
    file(vm, idx, "\\GAMES\\CHESS", 2, 70);
    HugeArrayLock(vm, idx, b, (void **) &h, (word *) &t);
    CHECK(h->fileCount == 2 && h->filesAtLevel == 2 &&
	  h->fileSizeAtLevel == 1500);
    HugeArrayUnlock(h);
    HugeArrayLock(vm, idx, a, (void **) &h, (word *) &t);
    CHECK(h->filesAtLevel == 3 && h->fileSizeAtLevel == 1570);
    HugeArrayUnlock(h);

    /* the entries of GAMES by number: 0 is the parent, then the dirs */
    p = 0;
    t = lock(vm, idx, ent, a, 0, &p, &locked);
    CHECK(t == ET_PARENT && locked == a);
    HugeArrayUnlock(p);
    t = lock(vm, idx, ent, a, 1, &p, &locked);
    CHECK(t == ET_DIR && locked == b);
    HugeArrayUnlock(p);
    t = lock(vm, idx, ent, a, 2, &p, &locked);
    CHECK(t == ET_DIR && locked == c);
    HugeArrayUnlock(p);
    /* CARDS: its two files come after the parent link */
    /* the entry array holds the files */
    HugeArrayAppend(vm, ent, 8, 0);
    HugeArrayAppend(vm, ent, 8, 0);
    HugeArrayAppend(vm, ent, 8, 0);
    t = lock(vm, idx, ent, b, 1, &p, &locked);
    CHECK(t == ET_FILE && locked == 0);
    HugeArrayUnlock(p);
    t = lock(vm, idx, ent, b, 2, &p, &locked);
    CHECK(t == ET_FILE && locked == 1);
    HugeArrayUnlock(p);
    (void) j;
    (void) d;

    /* the names and icons */
    name = "C:\\DATA\\GAME.EXE";
    CHECK(parse(&name) == 8 && strcmp(name, "GAME.EXE") == 0);
    name = "PLAIN";
    CHECK(parse(&name) == 5);
    name = "DIR\\";
    CHECK(parse(&name) == 0);
    CHECK(dosicon("RUN.EXE", F_EXEC) == EXEC);
    CHECK(dosicon("run.bat", F_EXEC) == EXEC);
    CHECK(dosicon("RUN.EXE", 0) == DOC);
    CHECK(dosicon("PIC.BMP", F_PICTURE) == PICTURE);
    CHECK(dosicon("PIC.gif", F_PICTURE) == PICTURE);
    CHECK(dosicon("A.ZIP", F_ARCHIVE) == ARCHIVE);
    CHECK(dosicon("A.ZIP", F_ARCHIVE | F_ZIP2FOLDER) == ARCHIVE_FOLDER);
    CHECK(dosicon("X.GEO", F_GEOS) == GEOS_EXEC);
    CHECK(dosicon("X.001", F_GEOS) == GEOS_DOC);
    CHECK(dosicon("README.TXT", F_EXEC | F_PICTURE | F_ARCHIVE | F_GEOS) ==
	  DOC);
    CHECK(dosicon("NOEXT", F_EXEC) == DOC);
    return XlatDone();
}
