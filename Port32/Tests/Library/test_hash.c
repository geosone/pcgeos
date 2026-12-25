/*
 * test_hash.c -- the hash library (Library/Hash, hash.geo as a library of
 * its entries, the order of hash32.gp): HashTableHash against the register
 * arithmetic of the asm (hand computed values), the mini heap (the order
 * the entries come in, growing, free, MHMarkFree / MHRestoreFree) and the
 * hash table over it (add, lookup, remove, duplicates, entries of one to
 * four bytes, resizing, a table in a block that moves while it grows).
 * The expectations are computed here from what the asm does, not by the
 * library (Port32/ABI.md 13fp).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char hash_geode[], ansic_geode[], math_geode[], ui_geode[];
extern const unsigned long hash_geode_size, ansic_geode_size, math_geode_size,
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

/* the entries, in the order of hash32.gp */
enum { E_CREATE, E_ADD, E_REMOVE, E_LOOKUP, E_HASH, E_RESIZE, E_MHCREATE,
       E_MHALLOC, E_MHFREE, E_MHMARK, E_MHRESTORE, E_ECMH, E_ECCHUNK,
       E_ECUSED, E_ECHT, E_COUNT };
static void *fn[E_COUNT];

typedef unsigned short word;
typedef unsigned char byte;
typedef dword dword32;		/* the data of an entry */

typedef word (*HashFn)(dword32 elt, void *header);
typedef short (*CompFn)(dword32 cb, dword32 elt, void *header);

#define F_C_API		0x0010
#define F_NO_REPEAT	0x0008
#define MH_NULL		0xffff
#define OPTR(mh, ch)	ConstructOptr(mh, ch)

static ChunkHandle Create(MemHandle mh, word flags, word hdr, word heads,
			  HashFn h, CompFn c)
{
    return ((ChunkHandle (*)(MemHandle, word, word, word, HashFn, CompFn))
	    fn[E_CREATE])(mh, flags, hdr, heads, h, c);
}
static int Add(optr ht, dword32 d)
{
    return ((unsigned char (*)(optr, dword32)) fn[E_ADD])(ht, d);
}
static int Lookup(int e, optr ht, word hash, dword32 cb, dword32 *out)
{
    return ((unsigned char (*)(optr, word, dword32, dword32 *))
	    fn[e])(ht, hash, cb, out);
}
static int Resize(optr ht, word n)
{
    return ((unsigned char (*)(optr, word)) fn[E_RESIZE])(ht, n);
}
static word Hash(const char *s)
{
    return ((word (*)(const char *)) fn[E_HASH])(s);
}
static ChunkHandle MHCreate(MemHandle mh, int size)
{
    return ((ChunkHandle (*)(MemHandle, byte)) fn[E_MHCREATE])(mh, size);
}
static word MHAlloc(optr heap)
{
    return ((word (*)(optr)) fn[E_MHALLOC])(heap);
}
static void MHFree(optr heap, word off)
{
    ((void (*)(optr, word)) fn[E_MHFREE])(heap, off);
}

/* ----- the string hash ----- */

/* what the asm does, register by register: cx holds the hash and is also
 * the counter of LOOPNZ (one less each round; the loop ends at zero) */
static word HashModel(const unsigned char *s)
{
    unsigned cx = 0, ax;
    unsigned char al = *s++;

    if (!al)
	return 0;
    for (;;) {
	ax = cx;			/* xchg ax, cx: ax = hash, cl = char */
	cx = al;			/* clr ch */
	ax = (ax * 0x3f) & 0xffff;	/* mul bx */
	cx = (cx + ax) & 0xffff;
	al = *s++;			/* lodsb; tst al */
	cx = (cx - 1) & 0xffff;		/* loopnz */
	if (cx == 0 || al == 0)
	    break;
    }
    return (word) cx;
}

static void StringHash(void)
{
    static const char *const t[] = {
	"", "a", "ab", "abc", "Hello, world", "hash.lib", "\x01", "\x01z",
	"The quick brown fox jumps over the lazy dog", "geos", "GEOS", 0 };
    int i;

    /* hand computed: "a" = 97 - 1; "ab" = ((97*0x3f) ... */
    CHECK(Hash("") == 0);
    CHECK(Hash("a") == 96);
    CHECK(Hash("ab") == (word) ((96 * 0x3f + 98) - 1));
    CHECK(Hash("ab") == 6145);
    /* the counter reaching zero ends the loop at once */
    CHECK(Hash("\x01") == 0);
    CHECK(Hash("\x01zz") == 0);
    for (i = 0; t[i]; i++)
	CHECK(Hash(t[i]) == HashModel((const unsigned char *) t[i]));
}

/* ----- the mini heap ----- */

static word Size(optr o)
{
    return LMemGetChunkSize(o);
}

static void MiniHeap(void)
{
    MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch;
    optr heap;
    word off[64], es, i, n;
    byte *p;

    CHECK(mh != 0);
    ch = MHCreate(mh, 4);
    CHECK(ch != 0);
    heap = OPTR(mh, ch);
    /* the heap is the header (8) and eight entries */
    es = (Size(heap) - 8) / 8;
    CHECK(Size(heap) == 8 + 8 * es);
    CHECK(es == 4 || es == 5);		/* 5 with the tags of an EC build */
    ((void (*)(optr)) fn[E_ECMH])(heap);
    /* the entries come in the order of the chunk */
    for (i = 0; i < 8; i++) {
	off[i] = MHAlloc(heap);
	CHECK(off[i] == 8 + i * es);
	((void (*)(optr, word)) fn[E_ECUSED])(heap, off[i]);
    }
    /* the ninth makes the heap grow by half (4 entries) */
    off[8] = MHAlloc(heap);
    CHECK(off[8] == 8 + 8 * es);
    CHECK(Size(heap) == 8 + 12 * es);
    p = LMemDeref(heap);
    n = p[4] | (p[5] << 8);		/* MHH_size */
    CHECK(n == 12);
    CHECK((p[2] | (p[3] << 8)) == 9);	/* MHH_count */
    /* free: the last freed comes first */
    MHFree(heap, off[2]);
    MHFree(heap, off[5]);
    CHECK(MHAlloc(heap) == off[5]);
    CHECK(MHAlloc(heap) == off[2]);
    /* the others of the grown part in order */
    CHECK(MHAlloc(heap) == off[8] + es);
    CHECK(MHAlloc(heap) == off[8] + 2 * es);
    CHECK(MHAlloc(heap) == off[8] + 3 * es);
    /* all twelve in use; the next one grows to 18 */
    off[9] = MHAlloc(heap);
    CHECK(off[9] == 8 + 12 * es);
    CHECK(Size(heap) == 8 + 18 * es);
    /* MHMarkFree / MHRestoreFree: the free list in the order of the heap */
    MHFree(heap, off[7]);
    MHFree(heap, off[1]);
    MHFree(heap, off[4]);
    ((void (*)(optr)) fn[E_MHMARK])(heap);
    ((void (*)(optr)) fn[E_MHRESTORE])(heap);
    ((void (*)(optr)) fn[E_ECMH])(heap);
    CHECK(MHAlloc(heap) == off[1]);
    CHECK(MHAlloc(heap) == off[4]);
    CHECK(MHAlloc(heap) == off[7]);
    /* the free ones of the end of the heap follow */
    CHECK(MHAlloc(heap) == off[9] + es);
    ((void (*)(optr, word)) fn[E_ECCHUNK])(heap, off[3]);
}

/* ----- the hash table ----- */

/* the data are the key: elements hashed by value * 7 (a hash with plenty of
 * collisions in a small table); compare by value */
static word HashByValue(dword32 elt, void *header)
{
    (void) header;
    return (word) (elt * 7);
}

static short CompByValue(dword32 cb, dword32 elt, void *header)
{
    (void) header;
    return cb == elt;
}

/* an entry of n bytes keeps the low n bytes */
static dword32 Keep(dword32 d, int n)
{
    return n >= 4 ? d : d & ((1ul << (8 * n)) - 1);
}

static void Table(int entrySize, word heads, word flags)
{
    MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch;
    optr ht;
    dword32 got, i, n = entrySize == 1 ? 200 : 700, base = 0x01020304u;
    word hash;
    int removed = 0;

    ch = Create(mh, F_C_API | flags | entrySize, 0, heads, HashByValue,
		CompByValue);
    CHECK(ch != 0);
    ht = OPTR(mh, ch);
    ((void (*)(optr)) fn[E_ECHT])(ht);
    for (i = 0; i < n; i++)
	CHECK(Add(ht, Keep(base + i * 3, entrySize)));
    /* the table lives in a block that was resized (and moved) on the way */
    ((void (*)(optr)) fn[E_ECHT])(ht);
    for (i = 0; i < n; i++) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	got = 0xdeadbeef;
	CHECK(Lookup(E_LOOKUP, ht, hash, d, &got));
	CHECK(got == d);
    }
    /* not there */
    hash = HashByValue(Keep(base + 1, entrySize), 0);
    CHECK(!Lookup(E_LOOKUP, ht, hash, Keep(base + 1, entrySize), &got) ||
	  entrySize < 4);
    /* a duplicate is not added */
    if (!(flags & F_NO_REPEAT)) {
	CHECK(!Add(ht, Keep(base, entrySize)));
	CHECK(!Add(ht, Keep(base + 30, entrySize)));
    }
    /* remove every second one */
    for (i = 0; i < n; i += 2) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	got = 0;
	CHECK(Lookup(E_REMOVE, ht, hash, d, &got));
	CHECK(got == d);
	removed++;
    }
    for (i = 0; i < n; i++) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	CHECK(!!Lookup(E_LOOKUP, ht, hash, d, &got) == (int) (i & 1));
    }
    /* the free entries are used again */
    for (i = 0; i < n; i += 2)
	CHECK(Add(ht, Keep(base + i * 3, entrySize)));
    /* resize: the same elements in more (and fewer) buckets */
    CHECK(Resize(ht, 211));
    ((void (*)(optr)) fn[E_ECHT])(ht);
    for (i = 0; i < n; i++) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	CHECK(Lookup(E_LOOKUP, ht, hash, d, &got) && got == d);
    }
    CHECK(Resize(ht, 5));
    for (i = 0; i < n; i++) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	CHECK(Lookup(E_LOOKUP, ht, hash, d, &got) && got == d);
    }
    CHECK(!Resize(ht, 0));
    /* remove all */
    for (i = 0; i < n; i++) {
	dword32 d = Keep(base + i * 3, entrySize);

	hash = HashByValue(d, 0);
	CHECK(Lookup(E_REMOVE, ht, hash, d, &got));
	CHECK(!Lookup(E_LOOKUP, ht, hash, d, &got));
    }
    (void) removed;
}

/* the header of a table may have room of the caller after it (zero) */
static void Header(void)
{
    MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch = Create(mh, F_C_API | 2, 61, 7, HashByValue,
			    CompByValue);
    byte *p;
    word hs, i;

    CHECK(ch != 0);
    p = LMemDerefHandles(mh, ch);
    /* the header size is the 61 rounded up to a word, then 7 buckets */
    hs = Size(OPTR(mh, ch)) - 2 * 7;
    CHECK(hs == 62);
    /* the part after HashTableHeader is zero */
    for (i = (sizeof(void *) == 8 ? 24 : 16); i < hs; i++)
	CHECK(p[i] == 0);
    /* and the buckets are empty */
    for (i = 0; i < 7; i++)
	CHECK(p[hs + 2 * i] == 0xff && p[hs + 2 * i + 1] == 0xff);
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    GeodeHandle lib, ansic;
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
    strcat(top, "HASHTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/hash.geo", hash_geode, hash_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("hash.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("hash.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i < E_COUNT; i++) {
	fn[i] = ProcGetLibraryEntry(lib, i);
	CHECK(fn[i] != 0);
    }
    FileSetStandardPath(SP_TOP);
    StringHash();
    MiniHeap();
    Header();
    for (i = 1; i <= 4; i++) {
	Table(i, 31, 0);
	Table(i, 3, 0);
    }
    Table(4, 101, F_NO_REPEAT);
    Table(2, 101, F_NO_REPEAT);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
