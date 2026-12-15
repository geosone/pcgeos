/*
 * test_accpnt.c -- the access point library (Library/AccPnt, accpnt.geo),
 * called through its entries (the order of accpnt32.gp, that of accpnt.gp):
 *   - entries are created with the next ID, 1, 2, ... (never 0), with
 *     their type, and show up in the init file's category "accpnt" (the
 *     list "contents" of 8 digits per entry);
 *   - string and integer properties, by name and as a standard property
 *     (the "pointer" with the AccessPointStandardProperty), the automatic
 *     form ("autoname"), read into a block and into a buffer, destroyed;
 *   - AccessPointGetEntries (all of a type, APT_ALL) in a chunk array;
 *   - locks: a locked entry cannot be changed or destroyed, an automatic
 *     standard property can; AccessPointInUse; the active access point
 *     replaces the ID of the routines without Direct;
 *   - the database survives the library (an init file read at attach), an
 *     ID that was used is not given again, a disabled ID is skipped;
 *   - the dialing options and the phone number with them applied: 7, 10
 *     and 11 digits, a preamble, the outside line and call waiting, the
 *     area code of the options, a number that is left alone.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <initfile.h>
#include <lmem.h>
#include <chunkarr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char accpnt_geode[], ansic_geode[], math_geode[],
    ui_geode[];
extern const unsigned long accpnt_geode_size, ansic_geode_size,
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

/* the entries (accpnt32.gp) */
enum { E_CREATE = 0, E_DESTROY = 1, E_GETTYPE = 2, E_SETSTR = 3, E_SETINT = 4,
       E_GETINT = 6, E_DESTROYPROP = 7, E_GETENTRIES = 8, E_COMPARE = 9,
       E_COMMIT = 10, E_GETBLOCK = 19, E_GETBUFFER = 20, E_ISVALID = 26,
       E_LOCK = 28, E_UNLOCK = 29, E_INUSE = 32, E_DESTROYDIRECT = 34,
       E_SETSTRDIRECT = 35, E_SETINTDIRECT = 36, E_GETINTDIRECT = 38,
       E_DESTROYPROPDIRECT = 39, E_GETACTIVE = 40, E_SETACTIVE = 41,
       E_GETBLOCKDIRECT = 45, E_GETBUFFERDIRECT = 46, E_SETDIAL = 51,
       E_GETDIAL = 52, E_GETPHONE = 53, E_LAST = 53 };

static GeodeHandle lib, ansic, ui;
static void *fn[E_LAST + 1];

/* AccessPointStandardProperty (CInclude/accpnt.goh) */
#define STD(p)	((const char *) (unsigned long) (p))
#define APSP_NAME	0x0
#define APSP_PHONE	0x2
#define APSP_USER	0x4
#define APSP_SECRET	0x6
#define APSP_USE_DIALING_OPTIONS	0x3a
#define APSP_LOCAL_DIALING_OPTIONS	0x3c
#define APSP_AUTOMATIC	0x4000
#define APT_INTERNET	1
#define APT_TERMINAL	2
#define APT_TELNET	3

typedef struct {
    char areaCode[4];
    char callWaiting[11];
    char outsideLine[11];
    unsigned char dialMethod;
    unsigned char tenDigit;
    unsigned char waitForDialtone;
} DialOpts;

typedef unsigned short word;
typedef word CreateFn(word, int);
typedef unsigned char DestroyFn(word);
typedef int GetTypeFn(word);
typedef unsigned char SetStrFn(word, const char *, const char *);
typedef unsigned char SetIntFn(word, const char *, int);
typedef unsigned char GetIntFn(word, const char *, int *);
typedef unsigned char GetBlockFn(word, const char *, MemHandle *, int *);
typedef unsigned char GetBufFn(word, const char *, char *, int *);
typedef unsigned char DestroyPropFn(word, const char *);
typedef word GetEntriesFn(MemHandle, word, int);
typedef unsigned char CompareFn(int, const char *);
typedef unsigned char ValidFn(word);
typedef void LockFn(word);
typedef word GetActiveFn(word);
typedef unsigned char SetActiveFn(word, word);
typedef void DialFn(DialOpts *);
typedef unsigned char PhoneFn(word, MemHandle *, int *);

#define F(type, n)	((type *) fn[n])

static word Create(int type)
{
    return F(CreateFn, E_CREATE)(0, type);
}

static int SetS(word id, const char *prop, const char *v)
{
    return F(SetStrFn, E_SETSTR)(id, prop, v);
}

static int GetS(word id, const char *prop, char *buf, int size, int *len)
{
    int l = size, r;

    r = F(GetBufFn, E_GETBUFFER)(id, prop, buf, &l);
    if (len)
	*len = l;
    return r;
}

/* the string as the init file has it */
static int Ini(word id, const char *key, char *buf)
{
    char cat[32];
    word size = 0;

    sprintf(cat, "accessPoint%04X", id);
    return InitFileReadStringBuffer(cat, key, buf, 200, &size);
}

static int Phone(word id, const char *phone, char *out)
{
    MemHandle h = 0;
    int len = 0;
    char *p;

    CHECK(!SetS(id, STD(APSP_PHONE), phone));
    if (!F(PhoneFn, E_GETPHONE)(id, &h, &len))
	return -1;
    p = MemLock(h);
    CHECK(len == (int) strlen(p));
    strcpy(out, p);
    MemUnlock(h);
    MemFree(h);
    return len;
}

static void Entries(void)
{
    word a, b, c, d;
    char buf[100];
    int len;

    {
	char cat[32];
	int k;

	InitFileDeleteCategory("accpnt");
	for (k = 1; k < 20; k++) {
	    sprintf(cat, "accessPoint%04X", k);
	    InitFileDeleteCategory(cat);
	}
    }
    a = Create(APT_INTERNET);
    b = Create(APT_TERMINAL);
    c = Create(APT_INTERNET);
    CHECK(a == 1 && b == 2 && c == 3);
    CHECK(F(GetTypeFn, E_GETTYPE)(a) == APT_INTERNET);
    CHECK(F(GetTypeFn, E_GETTYPE)(b) == APT_TERMINAL);
    CHECK(F(GetTypeFn, E_GETTYPE)(99) == 0);
    CHECK(F(ValidFn, E_ISVALID)(a) && !F(ValidFn, E_ISVALID)(99));
    CHECK(!InitFileReadStringBuffer("accpnt", "contents", buf, 100,
				    (word *) &len) || 1);
    {
	word size = 0;

	CHECK(!InitFileReadStringBuffer("accpnt", "contents", buf, 100,
					&size));
	CHECK(strstr(buf, "00010001") && strstr(buf, "00020002") &&
	      strstr(buf, "00030001"));
    }

    /* the properties */
    CHECK(!SetS(a, STD(APSP_NAME), "Home"));
    CHECK(!Ini(a, "name", buf) && !strcmp(buf, "Home"));
    CHECK(!GetS(a, STD(APSP_NAME), buf, 100, &len) && len == 4 &&
	  !strcmp(buf, "Home"));
    CHECK(!SetS(a, "custom", "xyz"));
    CHECK(!GetS(a, "custom", buf, 100, &len) && !strcmp(buf, "xyz"));
    CHECK(!SetS(a, STD(APSP_NAME | APSP_AUTOMATIC), "Auto"));
    CHECK(!Ini(a, "autoname", buf) && !strcmp(buf, "Auto"));
    CHECK(!SetS(a, STD(APSP_PHONE), "555-1234"));
    CHECK(!Ini(a, "phone", buf) && !strcmp(buf, "555-1234"));
    CHECK(!SetS(a, STD(APSP_SECRET), "pw"));
    CHECK(!Ini(a, "secret", buf));
    CHECK(SetS(99, STD(APSP_NAME), "x"));	/* no such entry: error */
    {
	MemHandle h = 0;
	int n = 0;
	char *p;

	CHECK(!F(GetBlockFn, E_GETBLOCK)(a, STD(APSP_NAME), &h, &n));
	CHECK(h && n == 4);
	p = MemLock(h);
	CHECK(!strcmp(p, "Home"));
	MemUnlock(h);
	MemFree(h);
	CHECK(F(GetBlockFn, E_GETBLOCK)(a, "nothere", &h, &n));
    }
    {
	int v = 0;

	CHECK(!F(SetIntFn, E_SETINT)(a, "speed", 9600));
	CHECK(!F(GetIntFn, E_GETINT)(a, "speed", &v) && v == 9600);
	CHECK(F(GetIntFn, E_GETINT)(a, "nospeed", &v));
	CHECK(!F(DestroyPropFn, E_DESTROYPROP)(a, "speed"));
	CHECK(F(GetIntFn, E_GETINT)(a, "speed", &v));
    }
    CHECK(F(CompareFn, E_COMPARE)(APSP_NAME, "name"));
    CHECK(F(CompareFn, E_COMPARE)(APSP_NAME, "NAME"));
    CHECK(!F(CompareFn, E_COMPARE)(APSP_PHONE, "name"));
    CHECK(F(CompareFn, E_COMPARE)(APSP_NAME | APSP_AUTOMATIC, "autoname"));

    /* the entries of a type, in a block of the caller */
    {
	MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	word ch;
	word *p;

	MemLock(mh);
	ch = F(GetEntriesFn, E_GETENTRIES)(mh, 0, APT_INTERNET);
	CHECK(ch && ChunkArrayGetCount(ConstructOptr(mh, ch)) == 2);
	p = ChunkArrayElementToPtr(ConstructOptr(mh, ch), 0, NULL);
	CHECK(p && *p == a);
	p = ChunkArrayElementToPtr(ConstructOptr(mh, ch), 1, NULL);
	CHECK(p && *p == c);
	ch = F(GetEntriesFn, E_GETENTRIES)(mh, ch, 0);
	CHECK(ChunkArrayGetCount(ConstructOptr(mh, ch)) == 3);
	MemUnlock(mh);
	MemFree(mh);
    }

    /* locks */
    F(LockFn, E_LOCK)(b);
    CHECK(F(DestroyFn, E_INUSE)(b));
    CHECK(SetS(b, STD(APSP_NAME), "locked"));
    CHECK(!SetS(b, STD(APSP_NAME | APSP_AUTOMATIC), "ok"));
    CHECK(F(DestroyFn, E_DESTROY)(b));
    CHECK(F(GetTypeFn, E_GETTYPE)(b) == APT_TERMINAL);
    F(LockFn, E_UNLOCK)(b);
    CHECK(!F(DestroyFn, E_INUSE)(b));
    CHECK(!SetS(b, STD(APSP_NAME), "unlocked"));

    /* the active access point replaces the ID */
    CHECK(F(GetActiveFn, E_GETACTIVE)(APT_INTERNET) == 0);
    CHECK(!F(SetActiveFn, E_SETACTIVE)(c, APT_INTERNET));
    CHECK(F(GetActiveFn, E_GETACTIVE)(APT_INTERNET) == c);
    CHECK(!SetS(a, STD(APSP_USER), "viaActive"));
    CHECK(!Ini(c, "user", buf) && !strcmp(buf, "viaActive"));
    CHECK(Ini(a, "user", buf));
    CHECK(!((unsigned char (*)(word, const char *, const char *)) fn[E_SETSTRDIRECT])(
	      a, STD(APSP_USER), "direct"));
    CHECK(!Ini(a, "user", buf) && !strcmp(buf, "direct"));
    InitFileDeleteEntry("accpnt", "active1");

    /* destroying */
    CHECK(!F(DestroyFn, E_DESTROY)(b));
    CHECK(F(GetTypeFn, E_GETTYPE)(b) == 0);
    CHECK(Ini(b, "name", buf));			/* its category is gone */
    d = Create(APT_TELNET);
    CHECK(d == 4);				/* b's ID is not used again */
    CHECK(F(DestroyFn, E_DESTROY)(d) == 0);
    CHECK(F(DestroyFn, E_DESTROY)(77));		/* no such entry */
}

static void Persistence(void)
{
    GeodeLoadError e;
    char buf[100];
    word id;

    /* the library is unloaded and loaded again: the entries come from the
     * init file */
    GeodeFreeLibrary(lib);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("accpnt.geo", 0, 0, &e);
    FileSetStandardPath(SP_TOP);
    CHECK(lib != 0);
    if (!lib)
	exit(1);
    {
	int i;

	for (i = 0; i <= E_LAST; i++)
	    fn[i] = ProcGetLibraryEntry(lib, i);
    }
    CHECK(F(GetTypeFn, E_GETTYPE)(1) == APT_INTERNET);
    CHECK(F(GetTypeFn, E_GETTYPE)(3) == APT_INTERNET);
    CHECK(F(GetTypeFn, E_GETTYPE)(2) == 0);
    CHECK(!GetS(1, STD(APSP_NAME), buf, 100, NULL) && !strcmp(buf, "Home"));
    /* an ID in "contents.disabled" is not given */
    InitFileWriteStringSection("accpnt", "contents.disabled", "00050001");
    InitFileWriteInteger("accpnt", "prevID", 4);
    id = Create(APT_INTERNET);
    CHECK(id == 6);
    /* a category in use is not given */
    InitFileWriteString("accessPoint0007", "name", "stale");
    id = Create(APT_INTERNET);
    CHECK(id == 8);
}

static void Dialing(void)
{
    DialOpts o, g;
    char out[200];
    word id = Create(APT_INTERNET);

    memset(&o, 0, sizeof(o));
    strcpy(o.areaCode, "555");
    strcpy(o.outsideLine, "9");
    strcpy(o.callWaiting, "*70,");
    o.dialMethod = 'P';
    o.tenDigit = 0;
    o.waitForDialtone = 1;
    F(DialFn, E_SETDIAL)(&o);
    memset(&g, 0xaa, sizeof(g));
    F(DialFn, E_GETDIAL)(&g);
    CHECK(!strcmp(g.areaCode, "555") && !strcmp(g.outsideLine, "9") &&
	  !strcmp(g.callWaiting, "*70,") && g.dialMethod == 'P' &&
	  !g.tenDigit && g.waitForDialtone);

    /* no options: the number as it is */
    CHECK(Phone(id, "(555) 123-4567", out) == 14 && !strcmp(out, "(555) 123-4567"));
    CHECK(!F(SetIntFn, E_SETINT)(id, STD(APSP_USE_DIALING_OPTIONS), 1));
    /* seven digits: the method, the outside line, call waiting (it has its
     * comma), the number as 3-4 */
    CHECK(Phone(id, "223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,223-4567"));
    /* ten digits with the area code of the options: left out */
    CHECK(Phone(id, "(555)223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,223-4567"));
    /* another area code: with it, "1-" in front */
    CHECK(Phone(id, "(444)223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,1-444-223-4567"));
    /* eleven digits with the 1 in front */
    CHECK(Phone(id, "1-444-223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,1-444-223-4567"));
    /* no 1 for long distance (APLDO_OMIT_ONE_FOR_LONG_DISTANCE) */
    CHECK(!F(SetIntFn, E_SETINT)(id, STD(APSP_LOCAL_DIALING_OPTIONS), 2));
    CHECK(Phone(id, "444-223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,444-223-4567"));
    /* always add the area code (APLDO_ALWAYS_ADD_AREA_CODE) to seven digits */
    CHECK(!F(SetIntFn, E_SETINT)(id, STD(APSP_LOCAL_DIALING_OPTIONS), 1));
    CHECK(Phone(id, "223-4567", out) > 0);
    CHECK(!strcmp(out, "P9,*70,1-555-223-4567"));
    CHECK(!F(SetIntFn, E_SETINT)(id, STD(APSP_LOCAL_DIALING_OPTIONS), 0));
    /* a preamble before the digits stays in front; garbage leaves the
     * number alone (with the method in front) */
    CHECK(Phone(id, "ATDT223-4567", out) > 0);
    CHECK(!strcmp(out, "PATDT9,*70,223-4567"));
    CHECK(Phone(id, "223-4567 ext 9", out) > 0);
    CHECK(!strcmp(out, "P223-4567 ext 9"));
    CHECK(Phone(id, "12345", out) > 0 && !strcmp(out, "P12345"));
    CHECK(Phone(id, "#223", out) > 0 && !strcmp(out, "P#223"));
    /* tone dialing, nothing in the outside line */
    memset(&o, 0, sizeof(o));
    o.dialMethod = 'T';
    o.waitForDialtone = 1;
    F(DialFn, E_SETDIAL)(&o);
    CHECK(Phone(id, "223-4567", out) > 0 && !strcmp(out, "T223-4567"));
    /* no phone number: no string */
    {
	MemHandle h = 0;
	int len;
	word id2 = Create(APT_INTERNET);

	CHECK(!F(PhoneFn, E_GETPHONE)(id2, &h, &len));
    }
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    int i;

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
    strcat(top, "ACCPNTTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/accpnt.geo", accpnt_geode, accpnt_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    {
	char ini[300];

	/* (an init file of an earlier run: the library reads it at attach) */
	sprintf(ini, "%s%cgeos.ini", top, sep);
	remove(ini);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("accpnt.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("accpnt.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    CHECK(fn[E_CREATE] && fn[E_GETBLOCK] && fn[E_GETPHONE]);
    FileSetStandardPath(SP_TOP);
    (void) ui;

    Entries();
    Persistence();
    Dialing();

    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
