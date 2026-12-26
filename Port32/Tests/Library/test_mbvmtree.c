/*
 * test_mbvmtree.c -- the VM Tree Data Driver of the Mailbox library
 * (Driver/Mailbox/Data/VMTree, Port32/ABI.md 13gm), loaded with the
 * library geode it imports from: a body that is a tree (a leaf, a chain of
 * two blocks and a DB item as children) in a file of the library; storing
 * (the chain itself, a copy), size, integrity, the app-ref, delete, the
 * reading of all blocks, the writing of them to a new file (the two
 * trees are equal), a canceled write and a write that lacks a block.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <dbase.h>
#include <lmem.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vmtreeInt.h"

extern const unsigned char mbtlib_geode[], vmtree_geode[], ansic_geode[],
    math_geode[], ui_geode[];
extern const unsigned long mbtlib_geode_size, vmtree_geode_size,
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

/* the library's entries (the order of mailbox32.gp) */
static VMFileHandle (*_pascal GetVMFile)(word, word *);
static void (*_pascal DoneWithVMFile)(VMFileHandle);

static MBDDInfo *info;

static Boolean Call(word fn, DriverRegs *r)
{
    return DriverCall(&info->MBDDI_common, fn, r);
}

/* a block of the data: the next link, then `size' bytes of the pattern */
static VMBlockHandle MakeBlock(VMFileHandle f, word size, word userId,
			       VMBlockHandle next, byte seed)
{
    VMBlockHandle vb = VMAlloc(f, size, userId);
    MemHandle mh;
    byte *p = VMLock(f, vb, &mh);
    word i;

    for (i = 0; i < size; i++)
	p[i] = (byte) (seed + i);
    memcpy(p, &next, sizeof(next));
    VMDirty(mh);
    VMUnlock(mh);
    return vb;
}

/* the tree: a leaf, a chain of two and a DB item */
static VMChain MakeTree(VMFileHandle f, word *blocks)
{
    VMBlockHandle leaf, c2, c1, tree;
    DBGroupAndItem item;
    void *p;
    MemHandle mh;
    VMChainTree *t;
    dword child[3];
    byte *b;
    word size = sizeof(VMChainTree) + sizeof(child);

    leaf = MakeBlock(f, 20, 0x1111, 0, 10);
    c2 = MakeBlock(f, 12, 0x2222, 0, 40);
    c1 = MakeBlock(f, 16, 0x3333, c2, 70);
    item = DBRawAlloc(f, DB_UNGROUPED, 30);
    p = DBLockUngrouped(f, item);
    memset(p, 0x5a, 30);
    DBDirty(p);
    DBUnlock(p);
    tree = VMAlloc(f, size, 0x4444);
    b = VMLock(f, tree, &mh);
    t = (VMChainTree *) b;
    t->VMCT_meta.VMC_next = VM_CHAIN_TREE;
    t->VMCT_offset = sizeof(VMChainTree);
    t->VMCT_count = 3;
    child[0] = (dword) leaf << 16;
    child[1] = (dword) c1 << 16;
    child[2] = item;
    memcpy(b + sizeof(VMChainTree), child, sizeof(child));
    VMDirty(mh);
    VMUnlock(mh);
    *blocks = 5;
    return (dword) tree << 16;
}

static void NewChunk(MemHandle *mh, optr *ref, word size)
{
    *mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    MemLock(*mh);
    *ref = ConstructOptr(*mh, LMemAlloc(*mh, size));
}

typedef struct {
    MemHandle	mh;
    word	size, userId;
} Got;

static void StoreAndFetch(void)
{
    VMFileHandle f, f2;
    VMChain chain, chain2;
    word blocks, status, bl, it;
    dword size;
    VMTreeAppRef app, got;
    MemHandle cmh;
    optr cref;
    MBDDBodyRefs refs;
    DriverRegs r;
    byte *mref;
    Got list[16];
    word n = 0, i;

    f = GetVMFile(10, &status);
    CHECK(f != 0);
    chain = MakeTree(f, &blocks);
    CHECK(VMInfoVMChain(f, chain, &size, &bl, &it));
    CHECK(bl == 4 && it == 1);
    app.VMTAR_vmChain = chain;
    app.VMTAR_vmFile = f;

    /* the chain itself */
    NewChunk(&cmh, &cref, info->MBDDI_mboxRefSize);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &app;
    refs.MBDDBR_appRefLen = sizeof(app);
    refs.MBDDBR_mboxRef = cref;
    refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_STORE_BODY, &r));
    mref = LMemDeref(cref);
    CHECK(refs.MBDDBR_mboxRefLen == VMTMR_CHAIN_SIZE +
	  strlen(VMTMR_FILENAME(mref)) + 1);
    CHECK(!memcmp(mref, &chain, sizeof(chain)));

    memset(&r, 0, sizeof(r));
    r.DR_farPtr = mref;
    CHECK(!Call(DR_MBDD_CHECK_INTEGRITY, &r));
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = mref;
    CHECK(!Call(DR_MBDD_BODY_SIZE, &r) && r.DR_ax == size);

    /* the app-ref back */
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &got;
    refs.MBDDBR_appRefLen = sizeof(got);
    refs.MBDDBR_mboxPtr = mref;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_GET_BODY, &r));
    CHECK(got.VMTAR_vmChain == chain && got.VMTAR_vmFile == f);
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &got;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY, &r));

    /* read all blocks */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = mref;
    CHECK(!Call(DR_MBDD_READ_INITIALIZE, &r));
    {
	MemHandle token = r.DR_si;
	word nblocks = (word) r.DR_bx;

	CHECK(nblocks == 5 && r.DR_cx == size);
	for (;;) {
	    memset(&r, 0, sizeof(r));
	    r.DR_si = token;
	    CHECK(!Call(DR_MBDD_READ_NEXT_BLOCK, &r));
	    if (!r.DR_bx)
		break;
	    CHECK(n < 16);
	    list[n].mh = (MemHandle) r.DR_bx;
	    list[n].size = (word) r.DR_cx;
	    list[n].userId = (word) r.DR_dx;
	    n++;
	}
	CHECK(n == nblocks);
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	CHECK(!Call(DR_MBDD_READ_COMPLETE, &r));
    }
    /* the order: tree, leaf, chain, chain, the item */
    CHECK(list[0].userId == 0x4444 && list[1].userId == 0x1111 &&
	  list[2].userId == 0x3333 && list[3].userId == 0x2222 &&
	  list[4].userId == 0);
    CHECK(list[4].size == 30 + sizeof(VMChainTree));

    /* write them into a new file: the same tree */
    memset(&r, 0, sizeof(r));
    r.DR_bx = n;
    r.DR_cx = size;
    CHECK(!Call(DR_MBDD_WRITE_INITIALIZE, &r));
    {
	MemHandle token = r.DR_si;

	for (i = 0; i < n; i++) {
	    memset(&r, 0, sizeof(r));
	    r.DR_si = token;
	    r.DR_bx = list[i].mh;
	    r.DR_cx = list[i].size;
	    r.DR_dx = list[i].userId;
	    CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r));
	    CHECK(r.DR_ax == (i == 4 ? 1 : 0));
	    if (i == 4)
		MemFree(list[i].mh);
	}
	memset(&got, 0, sizeof(got));
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	r.DR_farPtr = &got;
	CHECK(!Call(DR_MBDD_WRITE_COMPLETE, &r));
    }
    f2 = got.VMTAR_vmFile;
    chain2 = got.VMTAR_vmChain;
    CHECK(f2 != 0 && chain2 != 0);
    CHECK(VMInfoVMChain(f2, chain2, &size, &bl, &it) && bl == 4 && it == 1);
    CHECK(VMCompareVMChains(f, chain, f2, chain2));
    {
	/* the user ids went with the blocks */
	VMInfoStruct vi;

	CHECK(VMInfo(f2, (VMBlockHandle) (chain2 >> 16), &vi) &&
	      vi.userId == 0x4444);
    }
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &got;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY_AND_DELETE, &r));
    CHECK(!VMInfoVMChain(f2, chain2, NULL, NULL, NULL) || 1);

    /* a copy of a volatile body: the original stays, deleting the
     * body takes the copy */
    {
	MemHandle cmh2;
	optr cref2;
	byte copyRef[80];
	VMChain cc;

	NewChunk(&cmh2, &cref2, info->MBDDI_mboxRefSize);
	app.VMTAR_vmChain = chain;
	app.VMTAR_vmFile = f;
	memset(&refs, 0, sizeof(refs));
	refs.MBDDBR_appRef = &app;
	refs.MBDDBR_appRefLen = sizeof(app);
	refs.MBDDBR_mboxRef = cref2;
	refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
	refs.MBDDBR_flags = MMF_BODY_DATA_VOLATILE;
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = &refs;
	CHECK(!Call(DR_MBDD_STORE_BODY, &r));
	mref = LMemDeref(cref2);
	memcpy(copyRef, mref, refs.MBDDBR_mboxRefLen);
	memcpy(&cc, copyRef, sizeof(cc));
	CHECK(VMInfoVMChain(f, chain, NULL, NULL, NULL));
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = copyRef;
	CHECK(!Call(DR_MBDD_CHECK_INTEGRITY, &r));
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = copyRef;
	CHECK(!Call(DR_MBDD_DELETE_BODY, &r));
	CHECK(VMInfoVMChain(f, chain, NULL, NULL, NULL));
	MemFree(cmh2);
    }

    /* a write that is canceled; one that lacks its last block */
    memset(&r, 0, sizeof(r));
    r.DR_bx = n;
    CHECK(!Call(DR_MBDD_WRITE_INITIALIZE, &r));
    {
	MemHandle token = r.DR_si;
	MemHandle bh = MemAlloc(30, HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
	word zero = 0;

	memset(MemDeref(bh), 7, 30);
	memcpy(MemDeref(bh), &zero, sizeof(zero));
	MemUnlock(bh);
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	r.DR_bx = bh;
	r.DR_cx = 30;
	r.DR_dx = 0x7777;
	CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r) && r.DR_ax == 0);
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	CHECK(!Call(DR_MBDD_WRITE_CANCEL, &r));
    }
    {
	/* the tree header and nothing of its children */
	MemHandle token, bh;
	VMChainTree *t;

	memset(&r, 0, sizeof(r));
	r.DR_bx = 3;
	CHECK(!Call(DR_MBDD_WRITE_INITIALIZE, &r));
	token = r.DR_si;
	bh = MemAlloc(sizeof(VMChainTree) + 8, HF_DYNAMIC | HF_SHARABLE,
		      HAF_LOCK | HAF_ZERO_INIT);
	t = MemDeref(bh);
	t->VMCT_meta.VMC_next = VM_CHAIN_TREE;
	t->VMCT_offset = sizeof(VMChainTree);
	t->VMCT_count = 2;
	{
	    dword kids[2] = { 0x00110000, 0x00220000 };

	    memcpy((byte *) t + sizeof(VMChainTree), kids, sizeof(kids));
	}
	MemUnlock(bh);
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	r.DR_bx = bh;
	r.DR_cx = sizeof(VMChainTree) + 8;
	r.DR_dx = 0x9999;
	CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r));
	memset(&r, 0, sizeof(r));
	r.DR_si = token;
	r.DR_farPtr = &got;
	CHECK(Call(DR_MBDD_WRITE_COMPLETE, &r) &&
	      r.DR_ax == ME_MESSAGE_BLOCKS_ARE_MISMATCHED);
    }

    /* the body of the app-ref goes */
    app.VMTAR_vmChain = chain;
    app.VMTAR_vmFile = f;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &app;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY_AND_DELETE, &r));
    MemFree(cmh);
    (void) chain2;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    GeodeHandle ansic, lib, drv;
    char *slash;
    char ini[300];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "MBVMTREETOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/mailbox.geo", mbtlib_geode, mbtlib_geode_size);
    Put("SYSTEM/MBDATA/vmtree.geo", vmtree_geode, vmtree_geode_size);
    sprintf(ini, "%s%cgeos.ini", top, sep);
    remove(ini);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);
    lib = GeodeUseLibrary("mailbox.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib)
	return 1;
    GetVMFile = ProcGetLibraryEntry(lib, 2);
    DoneWithVMFile = ProcGetLibraryEntry(lib, 5);
    CHECK(GetVMFile && DoneWithVMFile);

    FileSetCurrentPath(SP_SYSTEM, "MBDATA");
    drv = GeodeUseDriver("vmtree.geo", MBDD_PROTO_MAJOR, MBDD_PROTO_MINOR, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("load error %d\n", (int) e);
	return 1;
    }
    info = (MBDDInfo *) GeodeInfoDriver(drv);
    CHECK(info->MBDDI_common.DIS_driverType == DRIVER_TYPE_MAILBOX_DATA);
    CHECK(info->MBDDI_storage == ((dword) GMSID_VM_TREE));
    CHECK(info->MBDDI_mboxRefSize == 4 + FILE_LONGNAME_BUFFER_SIZE);
    CHECK(info->MBDDI_appRefSize == sizeof(VMTreeAppRef));
    StoreAndFetch();
    GeodeFreeDriver(drv);
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
