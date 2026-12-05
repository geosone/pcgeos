/*
 * test_ansic.c -- GEOS's ANSI C library (Library/AnsiC, ansic.geo) in the
 * C kernel, each routine taken by its entry number (ansic.gp's), so the
 * host's C library of this program is never what is tested:
 *   - the string routines (string_asm.c, string.c): empty strings, the
 *     null as the char looked for, chars above 127, the limits of
 *     strncpy, strncmp and strncat, empty sets, strstr at the ends;
 *   - the memory routines (memory_asm.c): zero counts, memmove over
 *     itself in both directions, memset of an int, memccpy, and the old
 *     entries (MEMCPY_OLD...) being the same routines;
 *   - malloc (malloc_asm.c): small blocks over several heaps of a geode,
 *     8-aligned and apart, freed heaps going away, calloc zeroing
 *     reused memory, large blocks up to the word limit, realloc of
 *     both kinds in place and moved, the heaps of two geodes apart
 *     (compress.geo stands in for a second geode).
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ansic_geode[];
extern const unsigned long ansic_geode_size;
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

/* the entries (ansic.gp) */
enum {
    E_STRLEN = 2, E_STRCHR, E_STRRCHR, E_STRPOS, E_STRRPOS, E_STRCPY,
    E_STRNCPY, E_STRCMP, E_STRNCMP, E_STRCAT, E_STRNCAT_OLD, E_STRSPN,
    E_STRCSPN, E_STRPBRK, E_STRRPBRK, E_STRSTR, E_STRREV, E_ATOI, E_ITOA,
    E_MEMCCPY_OLD, E_MEMCPY_OLD, E_MEMSET_OLD, E_MEMCHR_OLD, E_MEMCMP_OLD,
    E_MALLOC, E_FREE, E_REALLOC,
    E_MEMCHR = 42, E_MEMCMP, E_MEMCPY, E_MEMMOVE, E_MEMSET, E_MEMCCPY,
    E_STRNCAT
};

static GeodeHandle lib, other;

static void *Entry(word n)
{
    void *p = ProcGetLibraryEntry(lib, n);

    CHECK(p != NULL);
    return p;
}

static word (*xstrlen)(const char *);
static char *(*xstrchr)(const char *, int);
static char *(*xstrrchr)(const char *, int);
static word (*xstrpos)(const char *, int);
static word (*xstrrpos)(const char *, int);
static char *(*xstrcpy)(char *, const char *);
static char *(*xstrncpy)(char *, const char *, size_t);
static int (*xstrcmp)(const char *, const char *);
static int (*xstrncmp)(const char *, const char *, size_t);
static char *(*xstrcat)(char *, const char *);
static char *(*xstrncat)(char *, const char *, size_t);
static word (*xstrspn)(const char *, const char *);
static word (*xstrcspn)(const char *, const char *);
static char *(*xstrpbrk)(const char *, const char *);
static char *(*xstrrpbrk)(const char *, const char *);
static char *(*xstrstr)(const char *, const char *);
static void (*xstrrev)(char *);
static int (*xatoi)(const char *);
static void (*xitoa)(int, char *);
static void *(*xmemchr)(const void *, int, size_t);
static int (*xmemcmp)(const void *, const void *, size_t);
static void *(*xmemcpy)(void *, const void *, size_t);
static void *(*xmemmove)(void *, const void *, size_t);
static void *(*xmemset)(void *, int, size_t);
static void *(*xmemccpy)(void *, void *, word, word);
static void *(*xmalloc)(word, GeodeHandle, word);
static void (*xfree)(void *, GeodeHandle);
static void *(*xrealloc)(void *, word, GeodeHandle);

static void Strings(void)
{
    char b[64], c[64];
    static char lng[301];
    const char *s = "hello, world";

    /* strlen */
    CHECK(xstrlen("") == 0);
    CHECK(xstrlen("abc") == 3);
    memset(lng, 'x', 300);
    lng[300] = 0;
    CHECK(xstrlen(lng) == 300);

    /* strchr, strrchr, strpos, strrpos */
    CHECK(xstrchr(s, 'o') == s + 4);
    CHECK(xstrrchr(s, 'o') == s + 8);
    CHECK(xstrchr(s, 'z') == NULL);
    CHECK(xstrrchr(s, 'z') == NULL);
    CHECK(xstrchr(s, 0) == s + 12);		/* the null is found */
    CHECK(xstrrchr(s, 0) == s + 12);
    CHECK(xstrchr("", 'a') == NULL);
    CHECK(xstrrchr("h", 'h') != NULL);
    CHECK(xstrchr("a\xe4z", 0xe4) != NULL);	/* the low byte counts */
    CHECK(xstrchr("a\xe4z", 0x1e4) != NULL);
    CHECK(xstrpos(s, 'l') == 2);
    CHECK(xstrrpos(s, 'l') == 10);
    CHECK(xstrpos(s, 'q') == 0xffff);
    CHECK(xstrrpos(s, 'q') == 0xffff);
    CHECK(xstrpos(s, 0) == 12);

    /* strcpy, strncpy */
    memset(b, '#', sizeof(b));
    CHECK(xstrcpy(b, "abc") == b);
    CHECK(memcmp(b, "abc\0#", 5) == 0);
    CHECK(xstrcpy(b, "") == b && b[0] == 0 && b[1] == 'b');
    memset(b, '#', sizeof(b));
    CHECK(xstrncpy(b, "abcdef", 3) == b);	/* no null when it fills */
    CHECK(memcmp(b, "abc#", 4) == 0);
    memset(b, '#', sizeof(b));
    CHECK(xstrncpy(b, "ab", 6) == b);		/* padded with nulls */
    CHECK(memcmp(b, "ab\0\0\0\0#", 7) == 0);
    memset(b, '#', sizeof(b));
    CHECK(xstrncpy(b, "ab", 0) == b && b[0] == '#');

    /* strcmp, strncmp */
    CHECK(xstrcmp("abc", "abc") == 0);
    CHECK(xstrcmp("", "") == 0);
    CHECK(xstrcmp("abc", "abd") < 0);
    CHECK(xstrcmp("abd", "abc") > 0);
    CHECK(xstrcmp("ab", "abc") < 0);
    CHECK(xstrcmp("abc", "ab") > 0);
    CHECK(xstrcmp("", "a") < 0);
    CHECK(xstrcmp("a", "\xe4") < 0);		/* chars are unsigned */
    CHECK(xstrcmp("\x7f", "\x80") < 0);
    CHECK(xstrcmp("\xff", "\x01") > 0);
    CHECK(xstrncmp("abc", "abd", 0) == 0);
    CHECK(xstrncmp("abc", "abd", 2) == 0);
    CHECK(xstrncmp("abc", "abd", 3) < 0);
    CHECK(xstrncmp("abd", "abc", 100) > 0);
    CHECK(xstrncmp("ab", "ab", 100) == 0);	/* stops at the null */
    CHECK(xstrncmp("ab", "abc", 100) < 0);
    CHECK(xstrncmp("\x80", "\x7f", 1) > 0);

    /* strcat, strncat (and its old entry) */
    strcpy(b, "foo");
    CHECK(xstrcat(b, "bar") == b && strcmp(b, "foobar") == 0);
    CHECK(xstrcat(b, "") == b && strcmp(b, "foobar") == 0);
    strcpy(b, "");
    CHECK(xstrcat(b, "x") == b && strcmp(b, "x") == 0);
    memset(b, '#', sizeof(b));
    strcpy(b, "ab");
    CHECK(xstrncat(b, "cdef", 2) == b);
    CHECK(memcmp(b, "abcd\0#", 6) == 0);
    CHECK(xstrncat(b, "ef", 10) == b && strcmp(b, "abcdef") == 0);
    memset(b, '#', sizeof(b));
    b[0] = 'a';
    b[1] = 0;
    CHECK(xstrncat(b, "zz", 0) == b && b[1] == 0 && b[2] == '#');
    CHECK(Entry(E_STRNCAT_OLD) == Entry(E_STRNCAT));

    /* strspn, strcspn, strpbrk, strrpbrk */
    CHECK(xstrspn("aabbc", "ab") == 4);
    CHECK(xstrspn("aabbc", "") == 0);
    CHECK(xstrspn("", "ab") == 0);
    CHECK(xstrspn("abc", "cba") == 3);
    CHECK(xstrcspn("hello", "lo") == 2);
    CHECK(xstrcspn("hello", "") == 5);
    CHECK(xstrcspn("hello", "xyz") == 5);
    CHECK(xstrcspn("", "a") == 0);
    CHECK(xstrpbrk(s, "ow") == s + 4);
    CHECK(xstrpbrk(s, "") == NULL);
    CHECK(xstrpbrk(s, "xyz") == NULL);
    CHECK(xstrrpbrk(s, "ol") == s + 10);
    CHECK(xstrrpbrk(s, "h") == s);
    CHECK(xstrrpbrk(s, "") == NULL);
    CHECK(xstrrpbrk("", "a") == NULL);

    /* strstr */
    CHECK(xstrstr(s, "world") == s + 7);
    CHECK(xstrstr(s, "hello") == s);
    CHECK(xstrstr(s, "d") == s + 11);
    CHECK(xstrstr(s, "") == s);
    CHECK(xstrstr("", "") != NULL);
    CHECK(xstrstr(s, "worlds") == NULL);
    CHECK(xstrstr("ab", "abc") == NULL);
    CHECK(xstrstr("aaab", "aab") != NULL);
    CHECK(xstrstr("ababac", "abac") != NULL);

    /* strrev, atoi, itoa (string.c) */
    strcpy(c, "abcd");
    xstrrev(c);
    CHECK(strcmp(c, "dcba") == 0);
    strcpy(c, "abc");
    xstrrev(c);
    CHECK(strcmp(c, "cba") == 0);
    c[0] = 0;
    xstrrev(c);
    CHECK(c[0] == 0);
    CHECK(xatoi("123abc") == 123);
    CHECK(xatoi("") == 0);
    CHECK(xatoi("-5") == 0);			/* no sign, as the asm */
    CHECK(xatoi("007") == 7);
    xitoa(-1234, c);
    CHECK(strcmp(c, "-1234") == 0);
    xitoa(0, c);
    CHECK(strcmp(c, "0") == 0);
    xitoa(32767, c);
    CHECK(strcmp(c, "32767") == 0);
}

static void Memory(void)
{
    unsigned char a[32], b[32];
    int i;

    for (i = 0; i < 32; i++)
	a[i] = (unsigned char) (i * 7);
    /* memchr */
    CHECK(xmemchr(a, 14, 32) == a + 2);
    CHECK(xmemchr(a, 14, 2) == NULL);
    CHECK(xmemchr(a, 0, 0) == NULL);
    CHECK(xmemchr(a, 0x100, 32) == a);		/* (unsigned char) value */
    CHECK(xmemchr("a\0b", 'b', 3) != NULL);	/* not stopped by a null */

    /* memcmp */
    memcpy(b, a, 32);
    CHECK(xmemcmp(a, b, 32) == 0);
    CHECK(xmemcmp(a, b, 0) == 0);
    b[5]++;
    CHECK(xmemcmp(a, b, 32) < 0);
    CHECK(xmemcmp(b, a, 32) > 0);
    CHECK(xmemcmp(a, b, 5) == 0);
    CHECK(xmemcmp("\x01", "\xff", 1) < 0);	/* bytes are unsigned */

    /* memcpy, memset */
    memset(b, 0, 32);
    CHECK(xmemcpy(b, a, 0) == b && b[0] == 0);
    CHECK(xmemcpy(b, a, 31) == b);
    CHECK(memcmp(b, a, 31) == 0 && b[31] == 0);
    CHECK(xmemset(b, 0x1ab, 5) == b);
    CHECK(b[0] == 0xab && b[4] == 0xab && b[5] == a[5]);
    CHECK(xmemset(b, 0, 0) == b && b[0] == 0xab);

    /* memmove, both ways over itself */
    for (i = 0; i < 32; i++)
	b[i] = (unsigned char) i;
    CHECK(xmemmove(b + 3, b, 10) == b + 3);
    for (i = 0; i < 10; i++)
	CHECK(b[3 + i] == i);
    CHECK(b[0] == 0 && b[2] == 2 && b[13] == 13);
    for (i = 0; i < 32; i++)
	b[i] = (unsigned char) i;
    CHECK(xmemmove(b, b + 3, 10) == b);
    for (i = 0; i < 10; i++)
	CHECK(b[i] == 3 + i);
    CHECK(b[10] == 10);
    CHECK(xmemmove(b, b, 32) == b && b[0] == 3);
    CHECK(xmemmove(b + 1, b, 0) == b + 1);

    /* memccpy: up to and with the char, returns the destination */
    memset(b, '#', 32);
    CHECK(xmemccpy(b, (void *) "abc:def", ':', 7) == b);
    CHECK(memcmp(b, "abc:#", 5) == 0);
    memset(b, '#', 32);
    CHECK(xmemccpy(b, (void *) "abcdef", ':', 4) == b);
    CHECK(memcmp(b, "abcd#", 5) == 0);
    memset(b, '#', 32);
    CHECK(xmemccpy(b, (void *) "abc", 'a', 0) == b && b[0] == '#');

    /* the old entries are the same routines */
    CHECK(Entry(E_MEMCCPY_OLD) == Entry(E_MEMCCPY));
    CHECK(Entry(E_MEMCPY_OLD) == Entry(E_MEMCPY));
    CHECK(Entry(E_MEMSET_OLD) == Entry(E_MEMSET));
    CHECK(Entry(E_MEMCHR_OLD) == Entry(E_MEMCHR));
    CHECK(Entry(E_MEMCMP_OLD) == Entry(E_MEMCMP));
}

#define NSMALL	200

static void Malloc(void)
{
    static unsigned char *p[NSMALL];
    unsigned char *q, *r;
    MemHandle h0, h1;
    int i, j, heaps = 0;

    /* small blocks: over several heaps, 8-aligned, apart */
    for (i = 0; i < NSMALL; i++) {
	word size = (word) (1 + (i * 37) % 120);

	p[i] = xmalloc(size, lib, 0);
	CHECK(p[i] != NULL);
	if (!p[i])
	    return;
	CHECK(((size_t) p[i] & 7) == 0);
	memset(p[i], i, size);
	CHECK(MemOwner(MemPtrToHandle(p[i])) == lib);
    }
    for (i = 0; i < NSMALL; i++) {
	word size = (word) (1 + (i * 37) % 120);

	for (j = 0; j < size; j++)
	    if (p[i][j] != (unsigned char) i)
		break;
	CHECK(j == size);
	if (i && MemPtrToHandle(p[i]) != MemPtrToHandle(p[i - 1]))
	    heaps++;
    }
    CHECK(heaps >= 5);			/* 1024-byte heaps */

    /* free every other one, the space is used again */
    for (i = 0; i < NSMALL; i += 2)
	xfree(p[i], lib);
    for (i = 0; i < NSMALL; i += 2) {
	p[i] = xmalloc(16, lib, 1);	/* calloc: reused memory zeroed */
	CHECK(p[i] != NULL);
	for (j = 0; j < 16; j++)
	    CHECK(p[i][j] == 0);
    }
    for (i = 1; i < NSMALL; i += 2) {
	word size = (word) (1 + (i * 37) % 120);

	for (j = 0; j < size; j++)
	    if (p[i][j] != (unsigned char) i)
		break;
	CHECK(j == size);
    }

    /* a heap that becomes empty goes away */
    q = p[0];
    h0 = MemPtrToHandle(q);
    CHECK(h0 != 0);
    for (i = 0; i < NSMALL; i++)
	if (MemPtrToHandle(p[i]) == h0) {
	    xfree(p[i], lib);
	    p[i] = NULL;
	}
    CHECK(MemPtrToHandle(q) == 0);
    for (i = 0; i < NSMALL; i++)
	if (p[i])
	    xfree(p[i], lib);

    /* large blocks */
    q = xmalloc(512, lib, 0);
    CHECK(q != NULL && ((size_t) q & 7) == 0);
    h1 = MemPtrToHandle(q);
    CHECK(h1 != 0 && MemOwner(h1) == lib);
    memset(q, 0x5a, 512);
    q = xrealloc(q, 40000, lib);		/* grows, the data kept */
    CHECK(q != NULL);
    if (q) {
	for (j = 0; j < 512 && q[j] == 0x5a; j++)
	    ;
	CHECK(j == 512);
	q[39999] = 1;
	q = xrealloc(q, 600, lib);		/* shrinks */
	CHECK(q != NULL && q[0] == 0x5a && q[511] == 0x5a);
	xfree(q, lib);
    }
    q = xmalloc(0xffff - 8, lib, 1);		/* the largest */
    CHECK(q != NULL);
    if (q) {
	CHECK(q[0] == 0 && q[0xffff - 9] == 0);
	xfree(q, lib);
    }
    CHECK(xmalloc(0xffff - 7, lib, 0) == NULL);
    CHECK(xmalloc(0xffff, lib, 0) == NULL);

    /* realloc of small blocks: in place, moved, to large */
    q = xmalloc(8, lib, 0);
    r = xmalloc(8, lib, 0);			/* right after it */
    CHECK(q && r);
    if (!q || !r)
	return;
    memcpy(q, "12345678", 8);
    CHECK(xrealloc(q, 4, lib) == q);		/* shrinks in place */
    CHECK(memcmp(q, "1234", 4) == 0);
    q = xrealloc(q, 100, lib);			/* moves (r is in the way) */
    CHECK(q != NULL && memcmp(q, "1234", 4) == 0);
    xfree(r, lib);
    r = xrealloc(q, 2000, lib);			/* becomes a large one */
    CHECK(r != NULL && memcmp(r, "1234", 4) == 0);
    CHECK(MemPtrToHandle(r) != 0 && r == (unsigned char *)
	  MemDeref(MemPtrToHandle(r)) + 8);
    CHECK(xrealloc(r, 0, lib) == NULL);	/* frees */
    q = xrealloc(NULL, 30, lib);		/* mallocs */
    CHECK(q != NULL);
    xfree(q, lib);

    /* the heaps of two geodes are apart (another library stands in for
     * a client: the main thread of this program belongs to no geode, so
     * NullHandle has no heap here) */
    q = xmalloc(20, other, 0);
    r = xmalloc(20, lib, 0);
    CHECK(q && r);
    if (q && r) {
	CHECK(MemPtrToHandle(q) != MemPtrToHandle(r));
	CHECK(MemOwner(MemPtrToHandle(q)) == other);
	xfree(q, other);
	xfree(r, lib);
    }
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
    strcat(top, "ANSITOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("ansic.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    other = GeodeUseLibrary("compress.geo", 0, 0, &e);
    CHECK(other != 0);
    xstrlen = Entry(E_STRLEN);
    xstrchr = Entry(E_STRCHR);
    xstrrchr = Entry(E_STRRCHR);
    xstrpos = Entry(E_STRPOS);
    xstrrpos = Entry(E_STRRPOS);
    xstrcpy = Entry(E_STRCPY);
    xstrncpy = Entry(E_STRNCPY);
    xstrcmp = Entry(E_STRCMP);
    xstrncmp = Entry(E_STRNCMP);
    xstrcat = Entry(E_STRCAT);
    xstrncat = Entry(E_STRNCAT);
    xstrspn = Entry(E_STRSPN);
    xstrcspn = Entry(E_STRCSPN);
    xstrpbrk = Entry(E_STRPBRK);
    xstrrpbrk = Entry(E_STRRPBRK);
    xstrstr = Entry(E_STRSTR);
    xstrrev = Entry(E_STRREV);
    xatoi = Entry(E_ATOI);
    xitoa = Entry(E_ITOA);
    xmemchr = Entry(E_MEMCHR);
    xmemcmp = Entry(E_MEMCMP);
    xmemcpy = Entry(E_MEMCPY);
    xmemmove = Entry(E_MEMMOVE);
    xmemset = Entry(E_MEMSET);
    xmemccpy = Entry(E_MEMCCPY);
    xmalloc = Entry(E_MALLOC);
    xfree = Entry(E_FREE);
    xrealloc = Entry(E_REALLOC);
    CHECK(ProcGetLibraryEntry(lib, 0) == NULL);	/* not ported yet */

    Strings();
    Memory();
    Malloc();

    if (other)
	GeodeFreeLibrary(other);
    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
