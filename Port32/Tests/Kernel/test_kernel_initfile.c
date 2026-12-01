/*
 * test_kernel_initfile.c -- the init file of the C kernel
 * (Library/Kernel/Initfile) on every host.
 *
 * A geos.ini with comments, blobs, escapes, odd spacing and case, a line
 * without "=", and "[paths] ini" naming a second file with LF line ends.
 * Checked: integers, booleans, strings (trimmed, unescaped, converted,
 * cut to the buffer), blocks, the chain of files (first only, read all,
 * all integers), string sections and their enumeration, writing strings
 * that need blobs and escapes and reading them back, data in one line
 * and in a blob, string sections written and deleted, deleting entries
 * and categories, InitFileCommit to the file and reading it again,
 * InitFileSave/Revert, InitFileGrab/Release,
 * InitFileMakeCanonicKeyCategory, and the HostFS name layout from
 * [system] primaryFSD (FSDLoadPrimary); layered init files: deletion
 * markers, barriers, merged and local-first lists with key.disabled,
 * and unmarked lists copied before an append.
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"
#include <initfile.h>

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

static void RemoveTree(const char *path)
{
    ghal_dir *d;
    ghal_fs_info info;
    char name[260], sub[400];

    if (ghal_fs_opendir(path, &d) == GHAL_OK) {
	while (ghal_fs_readdir(d, name, sizeof(name), &info) == GHAL_OK) {
	    sprintf(sub, "%s%c%s", path, HostFSSep(), name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(sub);
	    else {
		ghal_fs_set_attrs(sub, 0);
		ghal_fs_delete(sub);
	    }
	}
	ghal_fs_closedir(d);
    }
    ghal_fs_rmdir(path);
}

static void HostWrite(const char *name, const char *text)
{
    char path[400];
    ghal_file *f;
    size_t done;

    sprintf(path, "%s%c%s", top, HostFSSep(), name);
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
			     GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, text, strlen(text), &done);
    ghal_fs_close(f);
}

static size_t HostRead(const char *name, char *buf, size_t size)
{
    char path[400];
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, HostFSSep(), name);
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return 0;
    ghal_fs_read(f, buf, size - 1, &done);
    ghal_fs_close(f);
    buf[done] = 0;
    return done;
}

static const char geosIni[] =
    "; the test's init file\r\n"
    "[system]\r\n"
    "  Handles = 2500   ; comment\r\n"
    "fs = hostfs.geo\r\n"
    "this line has no equals sign\r\n"
    "Some Key=Value with  spaces   \r\n"
    "lower = MiXeD\r\n"
    "esc = a\\[b\\{c\\d\r\n"
    "empty =\r\n"
    "after = 1\r\n"
    "yes = TRUE\r\n"
    "no = False ; no\r\n"
    "bad = truely\r\n"
    "\r\n"
    "[ My Cat ]\r\n"
    "list = {\r\n"
    "first one\r\n"
    "second\r\n"
    "\r\n"
    "  third\r\n"
    "}\r\n"
    "esc = {\r\n"
    "x\\}y\\\\z;w\r\n"
    "}\r\n"
    "num = 7\r\n"
    "[paths]\r\n"
    "ini = SECOND.INI MISSING.INI\r\n";

static const char secondIni[] =
    "[system]\n"
    "fs = other.geo\n"
    "only2 = here\n"
    "[ my cat ]\n"
    "num = 8\n"
    "list = {\n"
    "fourth\n"
    "}\n";

static word ints[4], nints;

static Boolean IntCB(word v, void *data)
{
    (void) data;
    ints[nints++] = v;
    return FALSE;
}

static char sections[200];

static Boolean SectionCB(const char *s, word n, void *data)
{
    sprintf(sections + strlen(sections), "%u:%s|", n, s);
    return n == *(word *) data;
}

/* the string of cat/key ("" if there is none) */
static const char *Str(const char *cat, const char *key, word flags)
{
    static char buf[300];
    word n;

    if (InitFileReadStringBuffer(cat, key, buf, flags | sizeof(buf), &n))
	return "<none>";
    if (n != strlen(buf))
	return "<bad size>";
    return buf;
}

static void Reads(void)
{
    word v, n;
    Boolean b;
    char buf[8];
    MemHandle mh;

    CHECK(!InitFileReadInteger("system", "handles", &v) && v == 2500);
    CHECK(!InitFileReadInteger("SYSTEM", "HANDLES", &v) && v == 2500);
    CHECK(InitFileReadInteger("system", "fs", &v));
    CHECK(InitFileReadInteger("system", "nothere", &v));
    CHECK(InitFileReadInteger("nocat", "handles", &v));
    CHECK(!strcmp(Str("system", "fs", 0), "hostfs.geo"));
    CHECK(!strcmp(Str("system", "somekey", 0), "Value with  spaces"));
    CHECK(!strcmp(Str("system", "lower", IFCC_UPCASE << IFRF_CHAR_CONVERT_OFFSET),
		  "MIXED"));
    CHECK(!strcmp(Str("system", "lower", IFCC_DOWNCASE << IFRF_CHAR_CONVERT_OFFSET),
		  "mixed"));
    CHECK(!strcmp(Str("system", "esc", 0), "a[b{c\\d"));
    CHECK(!strcmp(Str("system", "empty", 0), ""));
    CHECK(!InitFileReadInteger("system", "after", &v) && v == 1);
    CHECK(!InitFileReadBoolean("system", "yes", &b) && b);
    CHECK(!InitFileReadBoolean("system", "no", &b) && !b);
    CHECK(InitFileReadBoolean("system", "bad", &b));
    CHECK(!strcmp(Str("mycat", "esc", 0), "x}y\\z;w"));
    CHECK(!InitFileReadInteger("my cat", "num", &v) && v == 7);

    /* cut to the buffer */
    CHECK(!InitFileReadStringBuffer("system", "fs", buf, sizeof(buf), &n) &&
	  n == 7 && !strcmp(buf, "hostfs."));
    CHECK(!InitFileReadStringBlock("system", "fs", &mh, 0, &n) && n == 10);
    if (mh) {
	CHECK(!strcmp(MemLock(mh), "hostfs.geo"));
	MemFree(mh);
    }
    CHECK(InitFileReadStringBlock("system", "none", &mh, 0, &n) && !mh);

    /* the chain */
    CHECK(!strcmp(Str("system", "only2", 0), "here"));
    CHECK(!strcmp(Str("system", "only2", IFRF_FIRST_ONLY), "<none>"));
    CHECK(!strcmp(Str("system", "fs", IFRF_READ_ALL),
		  "hostfs.geo\r\nother.geo"));
    nints = 0;
    CHECK(!InitFileReadAllInteger("mycat", "num", IntCB, NULL) &&
	  nints == 2 && ints[0] == 7 && ints[1] == 8);
    CHECK(InitFileReadAllInteger("mycat", "none", IntCB, NULL));

    /* sections */
    CHECK(!InitFileReadStringSectionBuffer("mycat", "list", 2, buf,
					   sizeof(buf), &n) &&
	  n == 7 && !strcmp(buf, "  third"));
    CHECK(InitFileReadStringSectionBuffer("mycat", "list", 0, buf,
					  sizeof(buf), &n));	/* too long */
    CHECK(InitFileReadStringSectionBuffer("mycat", "list", 3, buf,
					  sizeof(buf), &n));
    CHECK(!InitFileReadStringSectionBlock("mycat", "list", 3, &mh,
					  IFRF_READ_ALL, &n) && n == 6);
    if (mh) {
	CHECK(!strcmp(MemLock(mh), "fourth"));
	MemFree(mh);
    }
    sections[0] = 0;
    v = 99;
    CHECK(!InitFileEnumStringSection("mycat", "list", 0, SectionCB, &v));
    CHECK(!strcmp(sections, "0:first one|1:second|2:  third|"));
    sections[0] = 0;
    v = 1;
    CHECK(InitFileEnumStringSection("mycat", "list", 0, SectionCB, &v));
    CHECK(!strcmp(sections, "0:first one|1:second|"));
    CHECK(!InitFileEnumStringSection("nocat", "list", 0, SectionCB, &v));
}

static const char *const tricky[] = {
    "plain", " leading", "trailing\t", "semi;colon", "x[y{z}\\w",
    "line1\r\nline2", "lf\nonly", "cr\ronly", "", "{\\}", 0
};

static void Writes(void)
{
    word v, n, i;
    byte data[100], back[120];
    char key[8];
    MemHandle mh;
    dword t0 = InitFileGetTimeLastModified();
    Boolean b;

    /* new key in a category, replaced value, new category */
    InitFileWriteInteger("system", "newint", 65535);
    CHECK(!InitFileReadInteger("system", "newint", &v) && v == 65535);
    InitFileWriteString("system", "Some Key", "short");
    CHECK(!strcmp(Str("system", "somekey", 0), "short"));
    CHECK(!InitFileReadInteger("system", "after", &v) && v == 1);
    InitFileWriteString("mycat", "list", "one");	/* a blob replaced */
    CHECK(!strcmp(Str("mycat", "list", IFRF_FIRST_ONLY), "one"));
    CHECK(!InitFileReadInteger("mycat", "num", &v) && v == 7);
    InitFileWriteBoolean("new cat", "flag", TRUE);
    CHECK(!InitFileReadBoolean("newcat", "flag", &b) && b);
    InitFileWriteBoolean("new cat", "flag", FALSE);
    CHECK(!InitFileReadBoolean("newcat", "flag", &b) && !b);
    CHECK(InitFileGetTimeLastModified() >= t0);

    for (i = 0; tricky[i]; i++) {
	sprintf(key, "t%u", i);
	InitFileWriteString("tricky", key, tricky[i]);
    }
    for (i = 0; tricky[i]; i++) {
	sprintf(key, "t%u", i);
	CHECK(!strcmp(Str("tricky", key, 0), tricky[i]));
	if (strcmp(Str("tricky", key, 0), tricky[i]))
	    printf("  t%u: \"%s\"\n", i, Str("tricky", key, 0));
    }

    /* data: one line, then a blob */
    for (i = 0; i < sizeof(data); i++)
	data[i] = (byte) (i * 37 + 1);
    InitFileWriteData("data", "small", data, 5);
    InitFileWriteData("data", "big", data, sizeof(data));
    InitFileWriteData("data", "none", data, 0);
    CHECK(!InitFileReadDataBuffer("data", "small", back, sizeof(back), &n) &&
	  n == 5 && !memcmp(back, data, 5));
    CHECK(!InitFileReadDataBuffer("data", "big", back, sizeof(back), &n) &&
	  n == sizeof(data) && !memcmp(back, data, sizeof(data)));
    CHECK(!InitFileReadDataBuffer("data", "big", back, 10, &n) && n == 10);
    CHECK(!InitFileReadDataBuffer("data", "none", back, 10, &n) && n == 0);
    CHECK(!InitFileReadDataBlock("data", "big", &mh, &n) &&
	  n == sizeof(data));
    if (mh) {
	CHECK(!memcmp(MemLock(mh), data, sizeof(data)));
	MemFree(mh);
    }
    CHECK(InitFileReadDataBlock("data", "nope", &mh, &n) && !mh);

    /* string sections */
    InitFileWriteStringSection("sect", "s", "alpha");
    InitFileWriteStringSection("sect", "s", "beta gamma");
    InitFileWriteStringSection("sect", "s", "delta");
    CHECK(!strcmp(Str("sect", "s", 0), "alpha\r\nbeta gamma\r\ndelta"));
    InitFileDeleteStringSection("sect", "s", 1);
    CHECK(!strcmp(Str("sect", "s", 0), "alpha\r\ndelta"));
    InitFileDeleteStringSection("sect", "s", 1);
    CHECK(!strcmp(Str("sect", "s", 0), "alpha"));
    InitFileDeleteStringSection("sect", "s", 5);
    CHECK(!strcmp(Str("sect", "s", 0), "alpha"));
    InitFileDeleteStringSection("sect", "s", 0);
    CHECK(!strcmp(Str("sect", "s", 0), "<none>"));

    /* deleting: SECOND.INI has fs too, so a marker hides it */
    InitFileDeleteEntry("system", "fs");
    CHECK(!strcmp(Str("system", "fs", 0), "<none>"));
    CHECK(!strcmp(Str("system", "fs", IFRF_READ_ALL), "<none>"));
    CHECK(!InitFileReadInteger("system", "handles", &v) && v == 2500);
    InitFileDeleteCategory("tricky");
    CHECK(!strcmp(Str("tricky", "t0", 0), "<none>"));
    CHECK(!InitFileReadInteger("mycat", "num", &v) && v == 7);
    CHECK(!InitFileReadDataBuffer("data", "small", back, sizeof(back), &n) &&
	  n == 5);
}

/* what is in memory goes to geos.ini and comes back */
static void Commit(void)
{
    static char text[4000];
    word v;

    InitFileCommit();
    CHECK(HostRead("geos.ini", text, sizeof(text)) > 0);
    CHECK(strstr(text, "newint = 65535\r\n") != NULL);
    CHECK(strstr(text, "[new cat]\r\nflag = false\r\n") != NULL);
    CHECK(strstr(text, "fs = hostfs") == NULL);
    CHECK(strstr(text, "fs = @deleted\r\n") != NULL);
    InitFileReset();
    CHECK(!InitFileReadInteger("system", "newint", &v) && v == 65535);
    CHECK(!strcmp(Str("system", "only2", 0), "here"));

    /* Save, change, Revert */
    CHECK(!InitFileSave());
    InitFileWriteInteger("system", "newint", 1);
    CHECK(!InitFileRevert());
    CHECK(!InitFileReadInteger("system", "newint", &v) && v == 65535);

    /* a file without a line end at its end, and without geos.ini */
    HostWrite("geos.ini", "[a]\r\nx = 1");
    InitFileReset();
    InitFileWriteInteger("a", "y", 2);
    InitFileWriteInteger("b", "z", 3);
    InitFileCommit();
    HostRead("geos.ini", text, sizeof(text));
    CHECK(!strcmp(text, "[a]\r\nx = 1\r\ny = 2\r\n[b]\r\nz = 3\r\n"));
    {
	char path[400];
	sprintf(path, "%s%cgeos.ini", top, HostFSSep());
	ghal_fs_delete(path);
    }
    InitFileReset();
    CHECK(InitFileReadInteger("a", "x", &v));
    InitFileWriteString("c", "k", "v");
    InitFileCommit();
    HostRead("geos.ini", text, sizeof(text));
    CHECK(!strcmp(text, "[c]\r\nk = v\r\n"));
}

static void Grab(void)
{
    static const char g[] = "[g]\r\nk = 1\r\n";
    MemHandle mh = MemAlloc(sizeof(g), HF_SWAPABLE, HAF_STANDARD);
    word v;
    char *p;

    strcpy(MemLock(mh), g);
    MemUnlock(mh);
    CHECK(InitFileGrab(mh, 0, sizeof(g) - 1) == 0);
    CHECK(!InitFileReadInteger("g", "k", &v) && v == 1);
    CHECK(InitFileReadInteger("c", "k", &v));		/* not the file */
    InitFileWriteInteger("g", "k", 2);
    InitFileRelease();
    p = MemLock(mh);
    CHECK(!strncmp(p, "[g]\r\nk = 2\r\n\x1a", 13));
    MemUnlock(mh);
    CHECK(InitFileReadInteger("g", "k", &v));
    CHECK(!strcmp(Str("c", "k", 0), "v"));

    /* no init file */
    strcpy(MemLock(mh), "[g]\001");
    MemUnlock(mh);
    CHECK(InitFileGrab(mh, 0, 4) != 0);
    MemFree(mh);
}

/* [system] primaryFSD: the layout of HostFS names (FSD/fsdInit.c) */
static void PrimaryFSD(void)
{
    int was = HostFSDosNames();

    InitFileWriteString("system", "primaryFSD", "MSLFEC.GEO");
    FSDLoadPrimary();
    CHECK(HostFSDosNames() == (HostFSHostLongNames() ? HOSTFS_NAMES_DOS_LFN
						     : HOSTFS_NAMES_DOS));
    InitFileWriteString("system", "primaryFSD", "C:\\GEOWORKS\\os2.geo");
    FSDLoadPrimary();
    CHECK(HostFSDosNames() == HOSTFS_NAMES_DOS);
    InitFileWriteString("system", "primaryFSD", "hostfs.geo");
    FSDLoadPrimary();
    CHECK(HostFSDosNames() == HOSTFS_NAMES_LONG);
    InitFileDeleteEntry("system", "primaryFSD");
    FSDLoadPrimary();
#ifdef GEOS_HOST_DOS32
    CHECK(HostFSDosNames() != HOSTFS_NAMES_LONG);
#else
    CHECK(HostFSDosNames() == HOSTFS_NAMES_LONG);
#endif
    HostFSSetDosNames(was);
}

/* layered init files: deletion markers and lists (tini.md 9.1) */
static const char layerTop[] =
    "[paths]\r\n"
    "ini = NET.INI BASE.INI\r\n"
    "[k]\r\n"
    "marked = @deleted ; use the default\r\n"
    "barrier = local\r\n";

static const char layerNet[] =
    "[k]\r\n"
    "marked = factory\r\n"
    "num = 42\r\n"
    "flag = true\r\n"
    "data = 4142\r\n"
    "zero = 0\r\n"
    "barrier = @deleted\r\n"
    "items.list = Merged\r\n"
    "items = {\r\n"
    "A\r\n"
    "*.TXT = \"TeEd\",0\r\n"
    "B\r\n"
    "}\r\n"
    "lf.list = local-first\r\n"
    "lf = F1\r\n"
    "plain = {\r\n"
    "P1\r\n"
    "P2\r\n"
    "}\r\n";

static const char layerBase[] =
    "[k]\r\n"
    "barrier = base\r\n"
    "items = {\r\n"
    "B\r\n"
    "C\r\n"
    "}\r\n";

static void Layered(void)
{
    static char text[4000];
    byte back[8];
    word v, n;
    Boolean b;

    HostWrite("geos.ini", layerTop);
    HostWrite("NET.INI", layerNet);
    HostWrite("BASE.INI", layerBase);
    InitFileReset();

    /* a marker: missing for every type, outputs unchanged */
    CHECK(!strcmp(Str("k", "marked", 0), "<none>"));
    CHECK(!strcmp(Str("k", "marked", IFRF_FIRST_ONLY), "<none>"));
    CHECK(!strcmp(Str("k", "marked", IFRF_READ_ALL), "<none>"));
    v = 7;
    CHECK(InitFileReadInteger("k", "marked", &v) && v == 7);

    /* deleting a key a lower file has writes a marker */
    InitFileDeleteEntry("k", "num");
    CHECK(InitFileReadInteger("k", "num", &v));
    InitFileDeleteEntry("k", "flag");
    CHECK(InitFileReadBoolean("k", "flag", &b));
    InitFileDeleteEntry("k", "data");
    CHECK(InitFileReadDataBuffer("k", "data", back, sizeof(back), &n));
    InitFileDeleteEntry("k", "zero");		/* zero is a value */
    CHECK(InitFileReadInteger("k", "zero", &v));
    InitFileDeleteEntry("k", "num");		/* again: stays */
    CHECK(InitFileReadInteger("k", "num", &v));
    InitFileWriteInteger("k", "num", 5);	/* a write replaces it */
    CHECK(!InitFileReadInteger("k", "num", &v) && v == 5);
    InitFileWriteString("k", "only", "x");	/* no lower value: gone */
    InitFileDeleteEntry("k", "only");
    CHECK(!strcmp(Str("k", "only", 0), "<none>"));

    /* a lower marker is a barrier for the files after it */
    CHECK(!strcmp(Str("k", "barrier", 0), "local"));
    CHECK(!strcmp(Str("k", "barrier", IFRF_READ_ALL), "local"));
    InitFileDeleteEntry("k", "barrier");	/* no value below: gone */
    CHECK(!strcmp(Str("k", "barrier", 0), "<none>"));

    /* the text "@deleted" written is data */
    InitFileWriteString("k", "lit", "@deleted");
    CHECK(!strcmp(Str("k", "lit", 0), "@deleted"));

    /* a merged list: factory entries (NET, then BASE), each once */
    CHECK(!strcmp(Str("k", "items", 0), "A\r\n*.TXT = \"TeEd\",0\r\nB\r\nC"));
    CHECK(!strcmp(Str("k", "items", IFRF_FIRST_ONLY), "<none>"));
    InitFileWriteStringSection("k", "items", "D");
    CHECK(!strcmp(Str("k", "items", 0),
		  "A\r\n*.TXT = \"TeEd\",0\r\nB\r\nC\r\nD"));
    CHECK(!strcmp(Str("k", "items", IFRF_FIRST_ONLY), "D"));
    InitFileDeleteStringSection("k", "items", 0);	/* A: disabled */
    CHECK(!strcmp(Str("k", "items", 0), "*.TXT = \"TeEd\",0\r\nB\r\nC\r\nD"));
    CHECK(!strcmp(Str("k", "items.disabled", 0), "A"));
    InitFileDeleteStringSection("k", "items", 0);	/* spacing does not count */
    InitFileWriteStringSection("k", "items", "*.TXT=\"TeEd\", 0");
    CHECK(!strcmp(Str("k", "items.disabled", 0), "A"));
    CHECK(!strcmp(Str("k", "items", IFRF_FIRST_ONLY), "D"));
    InitFileWriteStringSection("k", "items", "A");	/* enabled again */
    CHECK(!strcmp(Str("k", "items.disabled", 0), "<none>"));
    CHECK(!strcmp(Str("k", "items", 0),
		  "A\r\n*.TXT = \"TeEd\",0\r\nB\r\nC\r\nD"));
    sections[0] = 0;
    v = 99;
    CHECK(!InitFileEnumStringSection("k", "items", 0, SectionCB, &v));
    CHECK(!strcmp(sections, "0:A|1:*.TXT = \"TeEd\",0|2:B|3:C|4:D|"));
    CHECK(!InitFileReadStringSectionBuffer("k", "items", 3, (char *) text,
					   sizeof(text), &n) &&
	  !strcmp(text, "C"));

    /* the string is the new list */
    InitFileWriteString("k", "items", "C\r\nE");
    CHECK(!strcmp(Str("k", "items", 0), "C\r\nE"));
    CHECK(!strcmp(Str("k", "items", IFRF_FIRST_ONLY), "E"));
    CHECK(!strcmp(Str("k", "items.disabled", 0),
		  "A\r\n*.TXT = \"TeEd\",0\r\nB"));
    InitFileWriteString("k", "items", "");		/* explicitly empty */
    CHECK(!strcmp(Str("k", "items", 0), ""));
    InitFileDeleteEntry("k", "items");			/* the factory list */
    CHECK(!strcmp(Str("k", "items", 0), "A\r\n*.TXT = \"TeEd\",0\r\nB\r\nC"));
    CHECK(!strcmp(Str("k", "items.disabled", 0), "<none>"));

    /* a primary marker blocks a merged list; an append lifts it */
    HostWrite("geos.ini", "[paths]\r\nini = NET.INI BASE.INI\r\n"
			  "[k]\r\nitems = @deleted\r\n");
    InitFileReset();
    CHECK(!strcmp(Str("k", "items", 0), "<none>"));
    InitFileWriteStringSection("k", "items", "B");
    CHECK(!strcmp(Str("k", "items", 0), "A\r\n*.TXT = \"TeEd\",0\r\nB\r\nC"));

    /* local-first, and an unmarked list copied before an append */
    InitFileWriteStringSection("k", "lf", "L1");
    CHECK(!strcmp(Str("k", "lf", 0), "L1\r\nF1"));
    InitFileWriteStringSection("k", "plain", "P3");
    CHECK(!strcmp(Str("k", "plain", IFRF_FIRST_ONLY), "P1\r\nP2\r\nP3"));
    InitFileDeleteStringSection("k", "plain", 0);
    CHECK(!strcmp(Str("k", "plain", 0), "P2\r\nP3"));
}

int main(int argc, char **argv)
{
    char canon[40], *slash;
    dword base;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    strncpy(top, argv[0], sizeof(top) - 8);
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "GITOP");
    else
	strcpy(top, "GITOP");
    RemoveTree(top);
    CHECK(ghal_fs_mkdir(top) == GHAL_OK);
    HostWrite("geos.ini", geosIni);
    HostWrite("SECOND.INI", secondIni);
    FileSetTopHostPath(top);
    KernelThreadInit(PRIORITY_STANDARD);
    CHECK(FileCreateDir("\\PRIVDATA") == 0);
    base = HandleCountUsed();

    Reads();
    Writes();
    Commit();
    Grab();
    PrimaryFSD();
    Layered();

    InitFileMakeCanonicKeyCategory(canon, "a;b[c]{ ~\001Z");
    CHECK(!strcmp(canon, "a3Bb5Bc5D7B 7E01Z"));

    InitFileReset();
    CHECK(HandleCountUsed() == base);
    RemoveTree(top);
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
