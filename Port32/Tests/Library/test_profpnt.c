/*
 * test_profpnt.c -- the profile point library (Library/ProfPnt,
 * profpnt.geo as a library of its entries, the order of profpnt32.gp):
 * profpnt.log in the document directory (the library's entry writes
 * "** Attached **" when it is loaded and the tallies and "** Detached **"
 * when it is freed), the named points, the nested routine timings and the
 * tallies, read back as the file the library wrote (Port32/ABI.md 13fq).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char profpnt_geode[], ansic_geode[], math_geode[], ui_geode[];
extern const unsigned long profpnt_geode_size, ansic_geode_size, math_geode_size,
    ui_geode_size;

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

/* the library's file */
static char logText[4096];
static size_t ReadLog(void)
{
    char path[300];
    ghal_file *f;
    size_t got = 0;

    sprintf(path, "%s%cDOCUMENT%cprofpnt.log", top, sep, sep);
    logText[0] = 0;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return 0;
    ghal_fs_read(f, logText, sizeof(logText) - 1, &got);
    ghal_fs_close(f);
    logText[got] = 0;
    return got;
}

enum { E_POINT, E_START, E_END, E_TALLY, E_DUMP, E_COUNT };
static void *fn[E_COUNT];

typedef unsigned short word;

static void Point(const char *s)
{
    ((void (*)(const char *)) fn[E_POINT])(s);
}
static void Start(const char *s)
{
    ((void (*)(const char *)) fn[E_START])(s);
}
static void End(void)
{
    ((void (*)(void)) fn[E_END])();
}
static word Tally(const char *s, word n)
{
    return ((word (*)(const char *, word)) fn[E_TALLY])(s, n);
}
static void Dump(void)
{
    ((void (*)(void)) fn[E_DUMP])();
}

/* the time of the line in the log that ends in text, or -1 if there is
 * none: "\t<time>\t<text>\r\n" with the time in five columns */
static int LineTime(const char *text)
{
    char pat[80];
    const char *p = logText, *q;
    int t;

    sprintf(pat, "\t%s\r\n", text);
    q = strstr(p, pat);
    if (!q)
	return -1;
    /* back to the tab before the number's field */
    q--;
    while (q > logText && *q != '\t')
	q--;
    if (sscanf(q + 1, "%d", &t) != 1)
	return -1;
    return t;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
    int i, t;
    size_t n;

    (void) argc;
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
    strcat(top, "PROFPTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("SYSTEM/profpnt.geo", profpnt_geode, profpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("profpnt.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("profpnt.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);

    /* attached: the file is there with its first line */
    n = ReadLog();
    CHECK(n > 0 && !strcmp(logText, "** Attached **\r\n"));

    /* a point is the time since the last one; no line if no time passed */
    TimerSleep(6);
    Point("alpha");
    TimerSleep(4);
    Point("beta");
    Point("beta2");		/* no time between: no line, or a small one */
    n = ReadLog();
    t = LineTime("alpha");
    CHECK(t >= 6);
    t = LineTime("beta");
    CHECK(t >= 4);
    /* a name with a star is always written, with time 0, and then as a
     * point without the star */
    TimerSleep(3);
    Point("*gamma");
    ReadLog();
    CHECK(strstr(logText, "\t0\t*gamma\r\n") != 0);
    CHECK(LineTime("gamma") >= 3);

    /* nested routines: the inner one at depth 1, the outer at depth 0;
     * the line is "\t<time>\t@<name>\t<depth>" */
    Start("outer");
    TimerSleep(3);
    Start("inner");
    TimerSleep(5);
    End();
    TimerSleep(2);
    End();
    ReadLog();
    {
	const char *q = strstr(logText, "\t@inner\t1\r\n");
	int ti = -1, to = -1;

	CHECK(q != 0);
	if (q) {
	    q--;
	    while (q > logText && *q != '\t')
		q--;
	    sscanf(q + 1, "%d", &ti);
	}
	CHECK(ti >= 5);
	q = strstr(logText, "\t@outer\t0\r\n");
	CHECK(q != 0);
	if (q) {
	    q--;
	    while (q > logText && *q != '\t')
		q--;
	    sscanf(q + 1, "%d", &to);
	}
	CHECK(to >= 10);
	CHECK(to > ti);
    }
    /* End without a Start writes nothing */
    n = strlen(logText);
    End();
    ReadLog();
    CHECK(strlen(logText) == n);

    /* tallies: the first call (0) takes a number, later calls count */
    CHECK(Tally("one", 0) == 1);
    CHECK(Tally("one", 1) == 1);
    CHECK(Tally("one", 1) == 1);
    CHECK(Tally("two", 0) == 2);
    Dump();
    ReadLog();
    CHECK(strstr(logText, "\t    3\t#one\r\n") != 0);
    CHECK(strstr(logText, "\t    1\t#two\r\n") != 0);
    /* at most 32 tallies: then 0xffff */
    for (i = 3; i <= 32; i++) {
	static char names[40][8];

	sprintf(names[i], "t%d", i);
	CHECK(Tally(names[i], 0) == i);
    }
    CHECK(Tally("overflow", 0) == 0xffff);

    /* detached: the tallies once more and the closing line */
    GeodeFreeLibrary(lib);
    ReadLog();
    CHECK(strstr(logText, "** Detached **\r\n\r\n") != 0);
    {
	const char *last = strstr(logText, "** Detached **");
	const char *p = logText;
	int count = 0;

	/* "#one" was written by Dump and again at the detach */
	while ((p = strstr(p, "#one\r\n")) != 0) {
	    count++;
	    p++;
	}
	CHECK(count == 2);
	CHECK(last != 0 && strstr(last, "#one") == 0);
    }
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
