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
 *     (compress.geo stands in for a second geode);
 *   - qsort and bsearch (stdlib_asm.c): 0 and 1 elements, equal keys,
 *     compare routines returning more than 16 bits, a nested qsort,
 *     bsearch on even and odd counts, before, between and after;
 *   - sprintf (stdio.c): each conversion and flag as the C of the 16-bit
 *     build has them (WWFixed %w, the precision taken as more width,
 *     %f skipped as X, NULL strings);
 *   - sscanf and fscanf (scanf.c): integers in each base and size,
 *     strings, sets, %c, %n, suppressed assignments, floats and doubles
 *     (FloatAsciiToFloat of math.geo, on the float stack math.geo made
 *     for this thread when ansic.geo was taken), a match failure, the
 *     end of the input; fscanf of a line of a stream;
 *   - the streams (stdio_asm.c), in a thread of a geode (the list of
 *     streams is in the geode's private data): write, read back by
 *     bytes, lines and blocks larger than the buffer, ftell and fseek
 *     while reading and writing, feof, fdopen and fdclose, fflush of all
 *     streams, rename, and malloc with NullHandle on that geode's heap.
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <thread.h>
#include <timer.h>
#include <stdarg.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ansic_geode[];
extern const unsigned long ansic_geode_size;
extern const unsigned char compress_geode[];
extern const unsigned long compress_geode_size;
extern const unsigned char math_geode[];
extern const unsigned long math_geode_size;
extern const unsigned char ui_geode[];
extern const unsigned long ui_geode_size;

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
enum {
    E_SPRINTF = 0, E_VSPRINTF, E_FSEEK = 29, E_FOPEN, E_FCLOSE, E_FTELL,
    E_FWRITE, E_FREAD, E_FGETC_OLD, E_FFLUSH, E_RENAME, E_FDOPEN,
    E_FDCLOSE, E_QSORT, E_BSEARCH, E_FEOF = 49, E_FGETS, E_FGETC,
    E_SSCANF, E_FSCANF
};

static GeodeHandle lib, other;

static void *Entry(word n)
{
    void *p = ProcGetLibraryEntry(lib, n);

    CHECK(p != NULL);
    return p;
}

static int (*xsscanf)(const char *, const char *, ...);
static int (*xfscanf)(void *, const char *, ...);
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
typedef int Cmp(const void *, const void *);
static void (*xqsort)(void *, word, word, Cmp *);
static void *(*xbsearch)(const void *, const void *, word, word, Cmp *);
static sword (*xsprintf)(char *, const char *, ...);
static sword (*xvsprintf)(char *, const char *, va_list);
typedef void XFILE;
static XFILE *(*xfopen)(const char *, const char *);
static XFILE *(*xfdopen)(FileHandle, const char *);
static int (*xfclose)(XFILE *);
static FileHandle (*xfdclose)(XFILE *);
static int (*xfseek)(XFILE *, dword, word);
static dword (*xftell)(XFILE *);
static word (*xfwrite)(const void *, word, word, XFILE *);
static word (*xfread)(void *, word, word, XFILE *);
static int (*xfgetc)(XFILE *);
static char *(*xfgets)(char *, int, XFILE *);
static int (*xfeof)(XFILE *);
static int (*xfflush)(XFILE *);
static int (*xrename)(const char *, const char *);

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

/* ---- qsort, bsearch ---- */

typedef struct { int key, seq; } Pair;

static int CmpInt(const void *a, const void *b)
{
    return *(const int *) a - *(const int *) b;
}

/* differences of more than 16 bits: only the sign may count */
static int CmpBig(const void *a, const void *b)
{
    long x = *(const int *) a, y = *(const int *) b;

    return x < y ? -0x10000 : x > y ? 0x20000 : 0;
}

static int CmpPair(const void *a, const void *b)
{
    return ((const Pair *) a)->key - ((const Pair *) b)->key;
}

static int nestedOK;

/* a compare routine that sorts too */
static int CmpNested(const void *a, const void *b)
{
    int t[3] = { 3, 1, 2 };

    xqsort(t, 3, sizeof(int), CmpInt);
    if (t[0] != 1 || t[1] != 2 || t[2] != 3)
	nestedOK = 0;
    return CmpInt(a, b);
}

static void Sort(void)
{
    int a[50], i, k, one = 7;
    Pair p[20];

    for (i = 0; i < 50; i++)
	a[i] = (i * 37) % 50 - 25;
    xqsort(a, 50, sizeof(int), CmpInt);
    for (i = 1; i < 50; i++)
	CHECK(a[i - 1] < a[i]);
    xqsort(&one, 1, sizeof(int), CmpInt);	/* 1 and 0: nothing */
    CHECK(one == 7);
    xqsort(NULL, 0, sizeof(int), CmpInt);
    for (i = 0; i < 50; i++)
	a[i] = 70000 * ((i * 13) % 50) - 1000000;
    xqsort(a, 50, sizeof(int), CmpBig);
    for (i = 1; i < 50; i++)
	CHECK(a[i - 1] < a[i]);
    for (i = 0; i < 20; i++) {
	p[i].key = (i * 7) % 4;
	p[i].seq = i;
    }
    xqsort(p, 20, sizeof(Pair), CmpPair);	/* equal keys */
    for (i = 1; i < 20; i++)
	CHECK(p[i - 1].key <= p[i].key);
    nestedOK = 1;
    for (i = 0; i < 10; i++)
	a[i] = 10 - i;
    xqsort(a, 10, sizeof(int), CmpNested);
    CHECK(nestedOK && a[0] == 1 && a[9] == 10);

    /* bsearch: every element, and the gaps, of odd and even counts */
    for (i = 0; i < 9; i++)
	a[i] = 10 * i;
    for (k = 8; k <= 9; k++)
	for (i = -1; i <= 10 * k; i++) {
	    int *f = xbsearch(&i, a, (word) k, sizeof(int), CmpInt);

	    if (i >= 0 && i % 10 == 0 && i / 10 < k)
		CHECK(f == a + i / 10);
	    else
		CHECK(f == NULL);
	}
    CHECK(xbsearch(&one, a, 0, sizeof(int), CmpInt) == NULL);
    i = 5;
    CHECK(xbsearch(&i, &i, 1, sizeof(int), CmpInt) == &i);
}

/* ---- sprintf ---- */

static sword V(char *b, const char *f, ...)
{
    va_list ap;
    sword n;

    va_start(ap, f);
    n = xvsprintf(b, f, ap);
    va_end(ap);
    return n;
}

#define SP(want, ...) \
    do { char b_[128]; sword n_ = xsprintf(b_, __VA_ARGS__); \
	 CHECK(strcmp(b_, want) == 0 && n_ == (sword) strlen(want)); \
	 if (strcmp(b_, want)) printf("  got \"%s\"\n", b_); } while (0)

static void Scanf(void)
{
    int i = 0, j = 0, n = 0;
    long l = 0;
    short h = 0;
    char s1[16], s2[16], c3[4];
    float f = 0;
    double d = 0;

    CHECK(xsscanf("  12 abc 3.5", "%d %s %lf", &i, s1, &d) == 3);
    CHECK(i == 12 && strcmp(s1, "abc") == 0 && d == 3.5);
    CHECK(xsscanf("-0.25e2 1e-3", "%f %lf", &f, &d) == 2);
    CHECK(f == -25.0f && d > 0.00099999 && d < 0.00100001);
    CHECK(xsscanf("ff 0x10 017 -7", "%x %i %i %ld", &i, &j, &n, &l) == 4);
    CHECK(i == 255 && j == 16 && n == 15 && l == -7);
    CHECK(xsscanf("70000", "%hd", &h) == 1 && h == (short) 70000);
    CHECK(xsscanf("abcXYZdef", "%[a-z]%3c%s", s1, c3, s2) == 3);
    CHECK(strcmp(s1, "abc") == 0 && memcmp(c3, "XYZ", 3) == 0 &&
	  strcmp(s2, "def") == 0);
    CHECK(xsscanf("12345", "%3d%n%d", &i, &n, &j) == 2);
    CHECK(i == 123 && n == 3 && j == 45);
    CHECK(xsscanf("1 2 3", "%*d %d %d", &i, &j) == 2 && i == 2 && j == 3);
    CHECK(xsscanf("12,x", "%d,%d", &i, &j) == 1);	/* match failure */
    CHECK(xsscanf("", "%d", &i) == -1);			/* no input */
    CHECK(xsscanf("abc", "a%sz", s1) == 1 && strcmp(s1, "bc") == 0);
}

static void Printf(void)
{
    char b[64];

    SP("plain", "plain");
    SP("", "");
    SP("-5|42|0", "%d|%d|%d", -5, 42, 0);
    SP("  -5|42   |00042", "%4d|%-5d|%05d", -5, 42, 42);
    SP("+7| 7|-7", "%+d|% d|% d", 7, 7, -7);
    SP("-2000000000|100000", "%ld|%d", -2000000000L, 100000);
    SP("65535|4000000000", "%u|%lu", 65535u, 4000000000ul);
    SP("ff|FF|0xff|0XFF|0", "%x|%X|%#x|%#X|%x", 255, 255, 255, 255, 0);
    SP("deadbeef", "%lx", 0xdeadbeeful);
    SP("abc|[  ab]|[ab  ]|", "%s|[%4s]|[%-4s]|%s", "abc", "ab", "ab",
       (char *) NULL);
    SP("x|%|y", "%c|%%|%c", 'x', 'y');
    SP("1.5000|-2.2500|3.0", "%w|%w|%w", (sdword) 0x18000,
       (sdword) -0x24000, (sdword) 0x30000);
    SP("X|9", "%f|%d", 1.5, 9);		/* %f is skipped */
    SP("X", "%q");
    SP("   7", "%*d", 4, 7);
    SP("12", "%.2d", 12);			/* precision: more width (2) */
    CHECK(xsprintf(b, "%5.2d|", 1) == 53);	/* width 52 */
    CHECK(V(b, "%s-%d", "v", 3) == 3 && strcmp(b, "v-3") == 0);
}

/* ---- the streams, in a thread of `other' ---- */

static volatile int streamsDone;

static void Streams(void)
{
    static char big[10000], back[10000];
    char line[64];
    XFILE *f;
    FileHandle fh;
    int i, c;
    unsigned char *m;

    for (i = 0; i < (int) sizeof(big); i++)
	big[i] = (char) ('a' + i % 26);
    (void) FileDelete("RENAMED.TXT");		/* of an earlier run */
    f = xfopen("STREAM.TXT", "w");
    CHECK(f != NULL);
    if (!f)
	return;
    CHECK(xfwrite("line one\nline two\n", 1, 18, f) == 18);
    CHECK(xftell(f) == 18);
    CHECK(xfwrite(big, 100, 100, f) == 100);	/* larger than the buffer */
    CHECK(xftell(f) == 10018);
    CHECK(xfwrite("end", 3, 1, f) == 1);
    CHECK(xfgetc(f) == EOF);			/* not open for reading */
    CHECK(xfclose(f) == 0);

    f = xfopen("STREAM.TXT", "r");
    CHECK(f != NULL);
    if (!f)
	return;
    CHECK(xfwrite("x", 1, 1, f) == 0);		/* not open for writing */
    CHECK(xfgetc(f) == 'l');
    CHECK(xftell(f) == 1);
    CHECK(xfgets(line, sizeof(line), f) == line);
    CHECK(strcmp(line, "ine one\n") == 0);
    CHECK(xfgets(line, 5, f) == line && strcmp(line, "line") == 0);
    CHECK(xfgets(line, 1, f) == line && line[0] == 0);
    CHECK(xfgets(line, sizeof(line), f) && strcmp(line, " two\n") == 0);
    CHECK(xftell(f) == 18);
    CHECK(xfread(back, 100, 100, f) == 100);	/* past the buffer */
    CHECK(memcmp(back, big, 10000) == 0);
    CHECK(!xfeof(f));
    CHECK(xfread(back, 1, 10, f) == 3 && memcmp(back, "end", 3) == 0);
    CHECK(xfeof(f));
    CHECK(xfgetc(f) == EOF);
    CHECK(xfgets(line, sizeof(line), f) == line &&
	  line[0] == (char) EOF && line[1] == 0);
    CHECK(xfseek(f, 5, FILE_POS_START) == 0);
    CHECK(!xfeof(f));
    CHECK(xfgetc(f) == 'o');
    CHECK(xfseek(f, 3, FILE_POS_RELATIVE) == 0);	/* from the reader */
    CHECK(xftell(f) == 9);
    CHECK(xfgetc(f) == 'l');
    CHECK(xfseek(f, (dword) -3, FILE_POS_END) == 0);
    CHECK(xfgetc(f) == 'e');
    CHECK(xfread(back, 0, 5, f) == 0);
    fh = xfdclose(f);				/* the file stays open */
    CHECK(fh != 0);
    CHECK(FileClose(fh, FALSE) == 0);

    /* the file opened for reading and writing, as a stream */
    fh = FileOpen("STREAM.TXT", FILE_ACCESS_RW | FILE_DENY_NONE);
    CHECK(fh != 0);
    f = xfdopen(fh, "r+");
    CHECK(f != NULL);
    if (!f)
	return;
    CHECK(xfgetc(f) == 'l');
    CHECK(xfseek(f, 0, FILE_POS_START) == 0);
    CHECK(xfwrite("LINE", 1, 4, f) == 1 * 4);
    CHECK(xftell(f) == 4);
    CHECK(xfflush(NULL) == 0);			/* all of the geode's */
    CHECK(xfdclose(f) == fh);
    CHECK(FilePos(fh, 0, FILE_POS_START) == 0);
    CHECK(FileRead(fh, line, 9, FALSE) == 9 &&
	  memcmp(line, "LINE one\n", 9) == 0);
    CHECK(FileClose(fh, FALSE) == 0);

    CHECK(xrename("STREAM.TXT", "RENAMED.TXT") == 0);
    CHECK(xfopen("STREAM.TXT", "r") == NULL);
    f = xfopen("RENAMED.TXT", "rN");
    CHECK(f != NULL);
    if (f) {
	c = xfgetc(f);
	CHECK(c == 'L');
	CHECK(xfclose(f) == 0);
    }
    CHECK(xrename("NOFILE.TXT", "X.TXT") != 0);
    CHECK(FileDelete("RENAMED.TXT") == 0);

    /* malloc for the current process (NullHandle): this geode's heap */
    m = xmalloc(20, 0, 0);
    CHECK(m != NULL);
    if (m) {
	CHECK(MemOwner(MemPtrToHandle(m)) == other);
	xfree(m, 0);
    }
}

/* fscanf reads a line into a buffer and scans that (where it leaves
 * the stream is a quirk of scanf.c: it seeks by the length of the line
 * plus the number of assignments, and is not tested) */
static void FScanf(void)
{
    XFILE *f;
    int i = 0;
    char w[16];

    f = xfopen("SCAN.TXT", "w");
    CHECK(f != NULL);
    if (!f)
	return;
    CHECK(xfwrite("42 word 7\nnext\n", 1, 15, f) == 15);
    CHECK(xfclose(f) == 0);
    f = xfopen("SCAN.TXT", "r");
    CHECK(f != NULL);
    if (!f)
	return;
    CHECK(xfscanf(f, "%d %s", &i, w) == 2);
    CHECK(i == 42 && strcmp(w, "word") == 0);
    CHECK(xfclose(f) == 0);
    CHECK(FileDelete("SCAN.TXT") == 0);
}

static word StreamThread(word v)
{
    (void) v;
    Streams();
    FScanf();
    streamsDone = 1;
    return 0;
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
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    /* math.geo imports the ui library (its float format controller) */
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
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
    xqsort = Entry(E_QSORT);
    xbsearch = Entry(E_BSEARCH);
    xsprintf = Entry(E_SPRINTF);
    xvsprintf = Entry(E_VSPRINTF);
    xfopen = Entry(E_FOPEN);
    xfdopen = Entry(E_FDOPEN);
    xfclose = Entry(E_FCLOSE);
    xfdclose = Entry(E_FDCLOSE);
    xfseek = Entry(E_FSEEK);
    xftell = Entry(E_FTELL);
    xfwrite = Entry(E_FWRITE);
    xfread = Entry(E_FREAD);
    xfgetc = Entry(E_FGETC);
    xfgets = Entry(E_FGETS);
    xfeof = Entry(E_FEOF);
    xfflush = Entry(E_FFLUSH);
    xrename = Entry(E_RENAME);
    CHECK(Entry(E_FGETC_OLD) == Entry(E_FGETC));
    xsscanf = (int (*)(const char *, const char *, ...)) Entry(E_SSCANF);
    xfscanf = (int (*)(void *, const char *, ...)) Entry(E_FSCANF);

    Strings();
    Memory();
    Malloc();
    Sort();
    Printf();
    Scanf();
    if (other) {
	int i;

	CHECK(ThreadCreate(PRIORITY_STANDARD, 0, StreamThread, 4096,
			   other) != 0);
	for (i = 0; i < 600 && !streamsDone; i++)
	    TimerSleep(1);
	CHECK(streamsDone);
    }

    if (other)
	GeodeFreeLibrary(other);
    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
