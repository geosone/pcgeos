/*
 * test_ibms.c -- the index based memory library (ibms.lib, Breadbox),
 * called through its entries (ProcGetLibraryEntry, the order of
 * ibms32.gp) in a booted kernel, in a VM file:
 *   - IBMS: blocks allocated, written, saved and found again after the
 *     group was closed and opened, resized, freed (an index is reused),
 *     the map index;
 *   - IBDLL: a doubly linked list of dwords in the blocks: insertion
 *     before an item, walking forward and back, delete, data, flags and
 *     the header data;
 *   - IBTree: a folder tree: data entries, a sub folder, counts, parent.
 */
#define XLAT		ibms
#define XLAT_TOP	"IBMSTOP"
#define XLAT_VM		"IBMS.VM"
#include "test_xlatbitmap.h"

enum { M_CREATE, M_OPEN, M_CLOSE, M_SAVE, M_DESTROY, M_ALLOC, M_FREE,
       M_LOCK, M_UNLOCK, M_DIRTY, M_GETMAP, M_SETMAP, M_RESIZE,
       L_CREATE, L_DESTROY, L_INSERT, L_DELETE, L_GETITEM, L_COUNT,
       L_GETDATA, L_SETDATA, L_GETFLAGS, L_SETFLAGS, L_GETHDR, L_SETHDR,
       L_PREV, L_NEXT,
       T_FCREATE, T_FDESTROY, T_INSDATA, T_INSFOLDER, T_DELETE, T_GETENTRY,
       T_COUNT, T_PARENT, T_GETDATA, T_SETDATA, T_GETFLAGS, T_SETFLAGS,
       T_PREV, T_NEXT, T_GETFOLDER, T_MOVETO };

typedef MemHandle H;
typedef dword I;
#define E(n)	ProcGetLibraryEntry(xlat, n)

static H (_pascal *mopen)(VMFileHandle, VMBlockHandle);
static void (_pascal *mclose)(H);
static void (_pascal *msave)(H);
static I (_pascal *malloc_)(H, word);
static void (_pascal *mfree)(H, I);
static void *(_pascal *mlock)(H, I);
static void (_pascal *munlock)(H, void *);
static void (_pascal *mdirty)(void *);
static void (_pascal *mresize)(H, I, word);

static void TestMemory(void)
{
    VMBlockHandle (_pascal *create)(VMFileHandle) = E(M_CREATE);
    I (_pascal *getmap)(H) = E(M_GETMAP);
    void (_pascal *setmap)(H, I) = E(M_SETMAP);
    void (_pascal *destroy)(VMFileHandle, VMBlockHandle) = E(M_DESTROY);
    VMBlockHandle blk = create(vm);
    H g;
    I a, b, c;
    byte *p;
    int i, bad;

    CHECK(blk != 0);
    g = mopen(vm, blk);
    CHECK(g != 0);
    a = malloc_(g, 100);
    b = malloc_(g, 40);
    CHECK(a != 0 && b != 0 && a != b);
    p = mlock(g, a);
    for (i = 0; i < 100; i++)
	p[i] = (byte) (i * 3);
    mdirty(p);
    munlock(g, p);
    p = mlock(g, b);
    memset(p, 0x5a, 40);
    mdirty(p);
    munlock(g, p);
    setmap(g, a);
    CHECK(getmap(g) == a);
    msave(g);
    mclose(g);

    /* opened again: the blocks are as they were */
    g = mopen(vm, blk);
    CHECK(g != 0 && getmap(g) == a);
    p = mlock(g, a);
    for (bad = 0, i = 0; i < 100; i++)
	bad += p[i] != (byte) (i * 3);
    CHECK(bad == 0);
    munlock(g, p);

    /* resized: the old data stays */
    mresize(g, a, 300);
    p = mlock(g, a);
    for (bad = 0, i = 0; i < 100; i++)
	bad += p[i] != (byte) (i * 3);
    CHECK(bad == 0);
    memset(p + 100, 0x77, 200);
    mdirty(p);
    munlock(g, p);

    /* a freed index is used again */
    mfree(g, b);
    c = malloc_(g, 40);
    CHECK(c == b);
    mfree(g, c);
    mclose(g);
    destroy(vm, blk);
}

static void TestList(void)
{
    VMBlockHandle blk = ((VMBlockHandle (_pascal *)(VMFileHandle)) E(M_CREATE))(vm);
    I (_pascal *lcreate)(H, dword) = E(L_CREATE);
    void (_pascal *ldestroy)(H, I) = E(L_DESTROY);
    I (_pascal *ins)(H, I, dword, word, I) = E(L_INSERT);
    void (_pascal *del)(H, I, I) = E(L_DELETE);
    I (_pascal *getitem)(H, I, dword) = E(L_GETITEM);
    dword (_pascal *count)(H, I) = E(L_COUNT);
    dword (_pascal *getdata)(H, I) = E(L_GETDATA);
    void (_pascal *setdata)(H, I, dword) = E(L_SETDATA);
    word (_pascal *getflags)(H, I) = E(L_GETFLAGS);
    void (_pascal *setflags)(H, I, word) = E(L_SETFLAGS);
    dword (_pascal *gethdr)(H, I) = E(L_GETHDR);
    void (_pascal *sethdr)(H, I, dword) = E(L_SETHDR);
    I (_pascal *prev)(H, I) = E(L_PREV);
    I (_pascal *next)(H, I) = E(L_NEXT);
    H g = mopen(vm, blk);
    I list, i10, i20, i30, i15, it;
    static const dword want[] = { 10, 15, 30 };
    int n;

    list = lcreate(g, 0xabcd0001);
    CHECK(list != 0 && gethdr(g, list) == 0xabcd0001);
    CHECK(count(g, list) == 0);
    /* 20 first, then 10 before it, 30 at the end (before nothing) */
    i20 = ins(g, list, 20, 2, 0);
    i10 = ins(g, list, 10, 1, i20);
    i30 = ins(g, list, 30, 3, 0);
    CHECK(i10 && i20 && i30 && count(g, list) == 3);
    CHECK(getitem(g, list, 0) == i10);
    CHECK(getitem(g, list, 0xffffffff) == i30);
    CHECK(getitem(g, list, 1) == i20);
    CHECK(next(g, i10) == i20 && next(g, i20) == i30 && next(g, i30) == 0);
    CHECK(prev(g, i30) == i20 && prev(g, i20) == i10 && prev(g, i10) == 0);
    CHECK(getdata(g, i20) == 20 && getflags(g, i30) == 3);
    setdata(g, i20, 15);
    setflags(g, i20, 0x55);
    CHECK(getdata(g, i20) == 15 && getflags(g, i20) == 0x55);
    i15 = i20;
    sethdr(g, list, 77);
    CHECK(gethdr(g, list) == 77);
    for (n = 0, it = getitem(g, list, 0); it; it = next(g, it), n++)
	CHECK(n < 3 && getdata(g, it) == want[n]);
    CHECK(n == 3);
    del(g, list, i10);
    CHECK(count(g, list) == 2 && getitem(g, list, 0) == i15 &&
	  prev(g, i15) == 0);
    del(g, list, i30);
    del(g, list, i15);
    CHECK(count(g, list) == 0 && getitem(g, list, 0) == 0);
    ldestroy(g, list);
    mclose(g);
}

static void TestTree(void)
{
    VMBlockHandle blk = ((VMBlockHandle (_pascal *)(VMFileHandle)) E(M_CREATE))(vm);
    I (_pascal *fcreate)(H) = E(T_FCREATE);
    void (_pascal *fdestroy)(H, I) = E(T_FDESTROY);
    I (_pascal *insdata)(H, I, I, dword, byte) = E(T_INSDATA);
    I (_pascal *insfolder)(H, I, I, I, dword, byte) = E(T_INSFOLDER);
    I (_pascal *tdel)(H, I, I) = E(T_DELETE);
    I (_pascal *getentry)(H, I, dword) = E(T_GETENTRY);
    dword (_pascal *tcount)(H, I) = E(T_COUNT);
    I (_pascal *parent)(H, I, I *) = E(T_PARENT);
    dword (_pascal *getdata)(H, I) = E(T_GETDATA);
    void (_pascal *setdata)(H, I, dword) = E(T_SETDATA);
    byte (_pascal *getflags)(H, I) = E(T_GETFLAGS);
    I (_pascal *getfolder)(H, I) = E(T_GETFOLDER);
    H g = mopen(vm, blk);
    I root, sub, e1, e2, e3, ps, pe;
    I back;

    root = fcreate(g);
    sub = fcreate(g);
    CHECK(root && sub && root != sub);
    e1 = insdata(g, root, 0, 111, 1);
    e2 = insfolder(g, root, 0, sub, 222, 2);
    e3 = insdata(g, root, 0, 333, 3);
    CHECK(e1 && e2 && e3 && tcount(g, root) == 3);
    CHECK(getentry(g, root, 0) == e1 && getentry(g, root, 1) == e2 &&
	  getentry(g, root, 0xffffffff) == e3);
    CHECK(getdata(g, e2) == 222 && getflags(g, e3) == 3);
    setdata(g, e1, 112);
    CHECK(getdata(g, e1) == 112);
    CHECK(getfolder(g, e2) == sub && getfolder(g, e1) == 0);
    insdata(g, sub, 0, 444, 4);
    insdata(g, sub, 0, 555, 5);
    CHECK(tcount(g, sub) == 2);
    pe = 0;
    ps = parent(g, sub, &pe);
    CHECK(ps == root && pe == e2);
    /* the entry before the first: inserted in front */
    insdata(g, root, e1, 100, 0);
    CHECK(getdata(g, getentry(g, root, 0)) == 100 && tcount(g, root) == 4);
    /* delete the sub folder's entry: the folder is handed back */
    back = tdel(g, root, e2);
    CHECK(back == sub && tcount(g, root) == 3);
    fdestroy(g, back);
    fdestroy(g, root);
    mclose(g);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    mopen = E(M_OPEN);
    mclose = E(M_CLOSE);
    msave = E(M_SAVE);
    malloc_ = E(M_ALLOC);
    mfree = E(M_FREE);
    mlock = E(M_LOCK);
    munlock = E(M_UNLOCK);
    mdirty = E(M_DIRTY);
    mresize = E(M_RESIZE);
    CHECK(mopen && mclose && msave && malloc_ && mfree && mlock && munlock &&
	  mdirty && mresize);
    if (fails)
	return XlatDone();
    TestMemory();
    TestList();
    TestTree();
    return XlatDone();
}
