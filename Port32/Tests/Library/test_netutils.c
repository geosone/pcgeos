/*
 * test_netutils.c -- the network utilities library (Library/NetUtils,
 * netutils.geo), called through its entries (the order of netutils32.gp,
 * that of netutils.gp): the random numbers (range, spread), HugeLMem
 * (chunks over several blocks, the limit of blocks and the wait for free
 * space with and without a timeout, the callback when space is free,
 * shrinking a chunk, destroying with chunks left) and the queues (order,
 * wrap around, growing with RESIZE_QUEUE up to the maximum, shrinking,
 * timeouts, a dead queue, QueueEnum).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <lmem.h>
#include <timer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char netutils_geode[], ansic_geode[], math_geode[],
    ui_geode[];
extern const unsigned long netutils_geode_size, ansic_geode_size,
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

typedef unsigned short word;
#define RESIZE_QUEUE 1
enum { E_HCREATE = 1, E_HFORCE, E_HDESTROY, E_HALLOC, E_HFREE, E_HLOCK,
       E_HUNLOCK, E_QCREATE, E_QDESTROY, E_QDEAD, E_ENQLOCK, E_ENQUNLOCK,
       E_ENQABORT, E_DEQLOCK, E_DEQUNLOCK, E_DEQABORT, E_QNUM, E_QENUM,
       E_RAND32, E_RAND8, E_RAND8C, E_RAND32C, E_HREALLOC, E_HCREATEC,
       E_HWAIT = 31, E_LAST = 31 };
static void *fn[E_LAST + 1];

typedef MemHandle HCreateFn(word, word, word);
typedef void HForceFn(MemHandle);
typedef unsigned char HDestroyFn(MemHandle);
typedef unsigned char HAllocFn(MemHandle, word, word, optr *);
typedef unsigned char HFreeFn(optr);
typedef void *HLockFn(MemHandle);
typedef void HUnlockFn(MemHandle);
typedef unsigned char HReallocFn(optr, word);
typedef void WaitCb(word);
typedef void HWaitFn(MemHandle, WaitCb *, word);
typedef ChunkHandle QCreateFn(MemHandle, word, unsigned char, word);
typedef void QOptrFn(optr);
typedef void *QLockFn(optr, word, word *);
typedef void QNumFn(optr, word *, word *);
typedef unsigned char QEnumCb(void *, word);
typedef void QEnumFn(optr, QEnumCb *, word);
typedef long R32Fn(void);
typedef int R8Fn(int);
#define F(type, n)	((type *) fn[n])

static void Random(void)
{
    int i, seen[10] = { 0 }, distinct = 0, bad = 0;
    long a, b;

    for (i = 0; i < 1000; i++) {
	int r = F(R8Fn, E_RAND8)(10);

	if (r < 0 || r >= 10)
	    bad++;
	else
	    seen[r]++;
    }
    CHECK(!bad);
    for (i = 0; i < 10; i++)
	distinct += seen[i] > 0;
    CHECK(distinct >= 5);
    CHECK(F(R8Fn, E_RAND8)(1) == 0);
    CHECK(F(R8Fn, E_RAND8C)(0) == 0);
    a = F(R32Fn, E_RAND32)();
    b = F(R32Fn, E_RAND32C)();
    CHECK(a != b);
}

static int gotFree;
static word gotArg;
static void FreeCb(word arg)
{
    gotFree++;
    gotArg = arg;
}

static void Huge(void)
{
    MemHandle h = F(HCreateFn, E_HCREATE)(0, 100, 200);
    optr c[40];
    int i, blocks = 0;
    MemHandle seenBlk[40];

    CHECK(h != 0);
    /* many chunks: several data blocks, each chunk keeps what is in it */
    for (i = 0; i < 40; i++) {
	char *p;

	CHECK(!F(HAllocFn, E_HALLOC)(h, 150, 0, &c[i]));
	p = LMemDeref(c[i]);
	memset(p, 'a' + i % 26, 150);
	F(HUnlockFn, E_HUNLOCK)(OptrToHandle(c[i]));
    }
    for (i = 0; i < 40; i++) {
	int j, dup = 0;

	for (j = 0; j < blocks; j++)
	    dup |= seenBlk[j] == OptrToHandle(c[i]);
	if (!dup)
	    seenBlk[blocks++] = OptrToHandle(c[i]);
    }
    CHECK(blocks > 1);
    for (i = 0; i < 40; i++) {
	char *p = F(HLockFn, E_HLOCK)(OptrToHandle(c[i]));

	CHECK(p && ((char *) LMemDeref(c[i]))[0] == 'a' + i % 26 &&
	      ((char *) LMemDeref(c[i]))[149] == 'a' + i % 26);
	F(HUnlockFn, E_HUNLOCK)(OptrToHandle(c[i]));
    }
    /* a smaller chunk (only shrinking) */
    MemLock(OptrToHandle(c[0]));
    CHECK(!F(HReallocFn, E_HREALLOC)(c[0], 50));
    CHECK(LMemGetChunkSize(c[0]) == 50);
    MemUnlock(OptrToHandle(c[0]));
    for (i = 0; i < 40; i++)
	CHECK(!F(HFreeFn, E_HFREE)(c[i]));
    /* nothing is left: it can be destroyed */
    CHECK(!F(HDestroyFn, E_HDESTROY)(h));

    /* one block only: the second chunk does not fit */
    h = F(HCreateFn, E_HCREATE)(1, 50, 100);
    CHECK(h != 0);
    CHECK(!F(HAllocFn, E_HALLOC)(h, 60, 0, &c[0]));
    F(HUnlockFn, E_HUNLOCK)(OptrToHandle(c[0]));
    CHECK(F(HAllocFn, E_HALLOC)(h, 60, 0, &c[1]));	/* no wait: error */
    {
	dword t = TimerGetCount();

	CHECK(F(HAllocFn, E_HALLOC)(h, 60, 6, &c[1]));	/* waits, then error */
	CHECK((word) (TimerGetCount() - t) >= 5);
    }
    gotFree = 0;
    F(HWaitFn, E_HWAIT)(h, FreeCb, 77);
    CHECK(!F(HFreeFn, E_HFREE)(c[0]));			/* its space is free */
    CHECK(gotFree == 1 && gotArg == 77);
    CHECK(!F(HAllocFn, E_HALLOC)(h, 60, 0, &c[1]));
    F(HUnlockFn, E_HUNLOCK)(OptrToHandle(c[1]));
    /* destroyed with a chunk left: an error, then no more allocations,
     * the last free destroys it */
    CHECK(F(HDestroyFn, E_HDESTROY)(h));
    CHECK(F(HAllocFn, E_HALLOC)(h, 10, 0, &c[2]));
    CHECK(!F(HFreeFn, E_HFREE)(c[1]));
}

static word elements[64];
static int enumSeen, enumStop;
static unsigned char EnumCb(void *e, word arg)
{
    elements[enumSeen++] = *(word *) e;
    return enumSeen >= arg && enumStop;
}

static int Enq(optr q, word v, word timeout, word *err)
{
    word *p = F(QLockFn, E_ENQLOCK)(q, timeout, err);

    if (!p)
	return 0;
    *p = v;
    F(QOptrFn, E_ENQUNLOCK)(q);
    return 1;
}

static int Deq(optr q, word *v, word timeout, word *err)
{
    word *p = F(QLockFn, E_DEQLOCK)(q, timeout, err);

    if (!p)
	return 0;
    *v = *p;
    F(QOptrFn, E_DEQUNLOCK)(q);
    return 1;
}

static void Queue(void)
{
    MemHandle blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    ChunkHandle ch = F(QCreateFn, E_QCREATE)(blk, sizeof(word), 4, 16);
    optr q = ConstructOptr(blk, ch);
    word i, v, err, n, cap;

    CHECK(blk && ch);
    F(QNumFn, E_QNUM)(q, &n, &cap);
    CHECK(n == 0 && cap == 4);
    /* empty: nothing to dequeue */
    CHECK(!Deq(q, &v, 0, &err) && err == 0);			/* QE_TIMEOUT */
    for (i = 1; i <= 4; i++)
	CHECK(Enq(q, i, 0, &err));
    CHECK(!Enq(q, 5, 0, &err) && err == 0);			/* full */
    /* wrap around */
    CHECK(Deq(q, &v, 0, &err) && v == 1);
    CHECK(Deq(q, &v, 0, &err) && v == 2);
    CHECK(Enq(q, 5, 0, &err));
    CHECK(Enq(q, 6, 0, &err));
    enumSeen = 0;
    enumStop = 0;
    F(QEnumFn, E_QENUM)(q, EnumCb, 0);
    CHECK(enumSeen == 4 && elements[0] == 3 && elements[1] == 4 &&
	  elements[2] == 5 && elements[3] == 6);
    enumSeen = 0;
    enumStop = 1;
    F(QEnumFn, E_QENUM)(q, EnumCb, 2);
    CHECK(enumSeen == 2);
    /* growing: a full queue with RESIZE_QUEUE (up to the maximum of 16) */
    for (i = 7; i <= 16; i++)
	CHECK(Enq(q, i, RESIZE_QUEUE, &err));
    F(QNumFn, E_QNUM)(q, &n, &cap);
    CHECK(n == 14 && cap == 16);
    CHECK(Enq(q, 17, RESIZE_QUEUE, &err));
    CHECK(Enq(q, 18, RESIZE_QUEUE, &err));
    CHECK(!Enq(q, 19, RESIZE_QUEUE, &err) && err == 4);		/* QE_TOO_BIG */
    /* the order is kept over all of it */
    for (i = 3; i <= 18; i++)
	CHECK(Deq(q, &v, 0, &err) && v == i);
    CHECK(!Deq(q, &v, 0, &err));
    F(QNumFn, E_QNUM)(q, &n, &cap);
    CHECK(n == 0);
    /* shrinking: a few elements through a big queue bring it back */
    for (i = 0; i < 6; i++) {
	CHECK(Enq(q, 100 + i, 0, &err));
	CHECK(Deq(q, &v, 0, &err) && v == 100 + i);
    }
    F(QNumFn, E_QNUM)(q, &n, &cap);
    CHECK(cap == 8);			/* (shrinks while a quarter is at least the start) */
    /* still works after it */
    for (i = 0; i < 4; i++)
	CHECK(Enq(q, 200 + i, 0, &err));
    for (i = 0; i < 4; i++)
	CHECK(Deq(q, &v, 0, &err) && v == 200 + i);
    /* an abort leaves the queue as it was */
    {
	word *p = F(QLockFn, E_ENQLOCK)(q, 0, &err);

	CHECK(p != NULL);
	F(QOptrFn, E_ENQABORT)(q);
	F(QNumFn, E_QNUM)(q, &n, &cap);
	CHECK(n == 0);
	CHECK(Enq(q, 9, 0, &err));
	p = F(QLockFn, E_DEQLOCK)(q, 0, &err);
	CHECK(p && *p == 9);
	F(QOptrFn, E_DEQABORT)(q);
	CHECK(Deq(q, &v, 0, &err) && v == 9);
    }
    /* a dead queue: those who wait are told */
    F(QOptrFn, E_QDEAD)(q);
    CHECK(!Deq(q, &v, 0, &err) && err == 2);			/* QE_DEAD */
    CHECK(!Enq(q, 1, 0, &err) && err == 2);
    F(QOptrFn, E_QDESTROY)(q);
    MemFree(blk);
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
    strcat(top, "NETUTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/netutils.geo", netutils_geode, netutils_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("netutils.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("netutils.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    for (i = 0; i <= E_LAST; i++)
	fn[i] = ProcGetLibraryEntry(lib, i);
    CHECK(fn[E_HCREATE] && fn[E_QCREATE] && fn[E_RAND8] && fn[E_HWAIT]);
    FileSetStandardPath(SP_TOP);
    Random();
    Huge();
    Queue();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
