/*
 * test_cookies.c -- the HTTP cookie library (Library/Cookies, cookies.geo
 * as a library of its entries, the order of cookies32.gp): Set-Cookie
 * headers parsed (CookieParse) and cookies set (CookieSet), the cookies
 * for a request found (CookieFind: the domain matches, the path is a
 * prefix, the most specific path first, secure cookies only on a secure
 * connection, expired ones not), the time of an Expires attribute parsed
 * (CookieParseTime), the persistent cookies written to cookies.txt
 * (CookiesWrite: not the session ones, not the expired ones), and read
 * again when the library is loaded anew.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>
#include <chunkarr.h>
#include <timedate.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char cookies_geode[], netutils_geode[], ansic_geode[],
    math_geode[], ui_geode[];
extern const unsigned long cookies_geode_size, netutils_geode_size,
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

/* the entries, in the order of cookies32.gp */
enum { E_FIND, E_PARSE, E_SET, E_WRITE, E_PARSETIME, E_COUNT };
static void *fn[E_COUNT];
/* netutils: HugeLMemLock, HugeLMemUnlock, HugeLMemFree (the cookies are
 * strings in a huge LMem block) */
enum { N_FREE = 5, N_LOCK, N_UNLOCK, N_COUNT };
static void *nfn[N_COUNT];

typedef struct {
    optr	cookie;
    int		pathLength;
} CookieSort;

static optr Find(const char *path, const char *host, int secure)
{
    char p[100], h[100];

    strcpy(p, path);
    strcpy(h, host);
    return ((optr (*)(char *, char *, short)) fn[E_FIND])(p, h, secure);
}

static void Parse(const char *path, const char *host, const char *header)
{
    char p[100], h[100], t[300];

    strcpy(p, path);
    strcpy(h, host);
    strcpy(t, header);
    ((void (*)(char *, char *, char *)) fn[E_PARSE])(p, h, t);
}

/* "name=value" of the cookies of a Find, in order, separated by spaces; the
 * list and the strings freed.  0 cookies: Find returned 0. */
static int Cookies(optr list, char *out, int size)
{
    word elSize;
    int i, n;

    out[0] = 0;
    if (!list)
	return 0;
    MemLock(OptrToHandle(list));
    n = ChunkArrayGetCount(list);
    for (i = 0; i < n; i++) {
	CookieSort *cs = ChunkArrayElementToPtr(list, i, &elSize);
	char *s = ((void *(*)(MemHandle)) nfn[N_LOCK])(OptrToHandle(cs->cookie));

	(void) s;
	s = LMemDeref(cs->cookie);
	if (strlen(out) + strlen(s) + 2 < (size_t) size) {
	    strcat(out, s);
	    strcat(out, " ");
	}
	((void (*)(MemHandle)) nfn[N_UNLOCK])(OptrToHandle(cs->cookie));
	((int (*)(optr)) nfn[N_FREE])(cs->cookie);
    }
    MemFree(OptrToHandle(list));
    return n;
}

static GeodeHandle lib, nlib;

static void Load(void)
{
    GeodeLoadError e;
    int i;

    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("cookies.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("cookies.geo: GeodeLoadError %d\n", (int) e);
	exit(1);
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    nlib = GeodeUseLibrary("netutils.geo", 0, 0, &e);
    CHECK(nlib != 0);
    for (i = N_FREE; i < N_COUNT; i++) {
	nfn[i] = ProcGetLibraryEntry(nlib, i);
	CHECK(nfn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);
}

static void Unload(void)
{
    GeodeFreeLibrary(lib);
    GeodeFreeLibrary(nlib);
}

/* the contents of the file cookies.txt of the private data directory */
static char fileText[1200];

static void ReadFile(void)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    fileText[0] = 0;
    sprintf(path, "%s%cPRIVDATA%ccookies.txt", top, sep, sep);
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return;
    ghal_fs_read(f, fileText, sizeof(fileText) - 1, &done);
    ghal_fs_close(f);
    fileText[done] = 0;
}

int main(int argc, char **argv)
{
    char *slash, out[400];
    GeodeLoadError e;
    GeodeHandle ansic;
    TimerDateAndTime t;
    char tm[64];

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
    strcat(top, "COOKTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/cookies.geo", cookies_geode, cookies_geode_size);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("PRIVDATA", NULL, 0);
    {
	char path[300];

	sprintf(path, "%s%cPRIVDATA%ccookies.txt", top, sep, sep);
	remove(path);
    }
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    Load();

    /* the time of an Expires attribute */
    memset(&t, 0, sizeof(t));
    strcpy(tm, "Wed, 09-Nov-2044 08:49:37 GMT");
    ((void (*)(char *, TimerDateAndTime *)) fn[E_PARSETIME])(tm, &t);
    printf("time: %u-%u-%u %u:%u:%u\n", t.TDAT_year, t.TDAT_month,
	   t.TDAT_day, t.TDAT_hours, t.TDAT_minutes, t.TDAT_seconds);
    CHECK(t.TDAT_year == 2044 && t.TDAT_month == 11 && t.TDAT_day == 9);
    CHECK(t.TDAT_hours == 8 && t.TDAT_minutes == 49 && t.TDAT_seconds == 37);

    /* headers of a site: a session cookie, one for a deeper path, a
     * persistent one, an expired one and a secure one */
    Parse("/index.html", "www.example.com",
	  "sid=abc123; path=/; domain=.example.com");
    Parse("/shop/index.html", "www.example.com", "cart=3; path=/shop");
    Parse("/", "www.example.com",
	  "pref=dark; expires=Fri, 01-Jan-2038 00:00:00 GMT; path=/; "
	  "domain=.example.com");
    Parse("/", "www.example.com",
	  "old=1; expires=Mon, 01-Jan-1990 00:00:00 GMT; path=/; "
	  "domain=.example.com");
    Parse("/", "www.example.com", "sec=1; path=/; domain=.example.com; secure");

    /* what a request gets: the deeper path first; not the expired one, not
     * the secure one on a plain connection */
    CHECK(Cookies(Find("/shop/item", "www.example.com", 0), out,
		  sizeof(out)) == 3);
    printf("shop:  %s\n", out);
    CHECK(!strncmp(out, "cart=3 ", 7));
    CHECK(strstr(out, "sid=abc123 ") && strstr(out, "pref=dark "));
    CHECK(!strstr(out, "old=") && !strstr(out, "sec="));
    /* outside /shop: not the cart */
    CHECK(Cookies(Find("/index.html", "www.example.com", 0), out,
		  sizeof(out)) == 2);
    printf("root:  %s\n", out);
    CHECK(!strstr(out, "cart="));
    /* a secure connection: the secure one too */
    CHECK(Cookies(Find("/index.html", "www.example.com", 1), out,
		  sizeof(out)) == 3);
    printf("https: %s\n", out);
    CHECK(strstr(out, "sec=1 ") != NULL);
    /* another host: none */
    CHECK(Cookies(Find("/", "www.other.org", 0), out, sizeof(out)) == 0);
    /* a sibling host of the domain: the same ones */
    CHECK(Cookies(Find("/", "shop.example.com", 0), out, sizeof(out)) == 2);

    /* CookieSet directly (the default path is the request's directory, the
     * default domain the host); a cookie of the same path, name and domain
     * is replaced */
    {
	char p[40], h[40];

	strcpy(p, "/a/b/c.html");
	strcpy(h, "host.test");
	((void (*)(char *, char *, const char *, const char *, const char *,
		   const char *, const char *, short)) fn[E_SET])(
	    p, h, "k", "v1", NULL, NULL, NULL, 0);
	((void (*)(char *, char *, const char *, const char *, const char *,
		   const char *, const char *, short)) fn[E_SET])(
	    p, h, "k", "v2", NULL, NULL, NULL, 0);
    }
    CHECK(Cookies(Find("/a/b/x", "host.test", 0), out, sizeof(out)) == 1);
    printf("set:   %s\n", out);
    CHECK(!strcmp(out, "k=v2 "));
    CHECK(Cookies(Find("/a/x", "host.test", 0), out, sizeof(out)) == 0);

    /* written: the persistent cookie, not the session ones nor the expired
     * one */
    ((void (*)(void)) fn[E_WRITE])();
    ReadFile();
    printf("cookies.txt:\n%s", fileText);
    CHECK(strstr(fileText, "pref") && strstr(fileText, "dark"));
    CHECK(!strstr(fileText, "abc123") && !strstr(fileText, "cart") &&
	  !strstr(fileText, "old") && !strstr(fileText, "sec"));

    /* the library loaded anew reads the file: only the persistent one */
    Unload();
    Load();
    CHECK(Cookies(Find("/", "www.example.com", 0), out, sizeof(out)) == 1);
    printf("again: %s\n", out);
    CHECK(!strcmp(out, "pref=dark "));
    Unload();

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
