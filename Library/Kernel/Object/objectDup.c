/*
 * objectDup.c -- duplicating resources and the saved-block list (after
 * objectDup.asm; GeodeDuplicateResource is in geodesResource.c).
 *
 * A resource is duplicated from the module's data (the GocResource that
 * goc -cg made), as the asm kernel read it from the geode file: the
 * source block itself is not used, so it may be in memory.  The copy is
 * relocated as a resource is when it is loaded, with two differences:
 *
 *  - references to the template resource itself lead to the copy
 *    (OLMBH_resource, objectReloc.c; glue's ORS_CURRENT_BLOCK);
 *  - other resources are those of the template's owner, unless the new
 *    owner runs the same geode (another instance of the same
 *    application): then they are the new owner's.
 *
 * A duplicated block of a detachable resource, and a block given to
 * ObjSaveBlock, goes onto the saved-block list of its owner (a
 * SIG_SAVED_BLOCK handle per block: HE_otherInfo is the block, HE_size
 * the VM ID, HE_next the next one).  With a state file (objectFile.c)
 * the VM ID is the block's VM block handle in it; without, an odd number
 * (the VM block comes with ObjAssocVMFile).
 */
#include "kernelC.h"
#include "geosmod.h"
#include <vm.h>

#include <string.h>

/* ---------------------------------------------------------------------
 * The saved-block list
 * ------------------------------------------------------------------- */

void ObjAddToSavedList(MemHandle mh, word id)
{
    GeodeHandle owner = MemOwner(mh);
    GeodeCore *c;
    Handle sb;

    GeodeLock();
    c = GeodeCoreOf(owner);
    if (c) {
	sb = HandleAlloc(SIG_SAVED_BLOCK, owner);
	if (!sb)
	    KernelFatal(HANDLE_TABLE_FULL);
	if (!id && c->GC_vmHandle)	/* AllocEmptyVMBlock */
	    id = VMAlloc(c->GC_vmHandle, 0, ObjSavedBlockUserID(mh));
	if (!id) {
	    /* the next odd ID (the asm kernel's, without a state file) */
	    Handle o;
	    id = 1;
	    for (o = c->GC_savedBlocks; o; o = HandleEntryOf(o)->HE_next)
		if ((HandleEntryOf(o)->HE_size & 1) &&
		    HandleEntryOf(o)->HE_size >= id)
		    id = (word) (HandleEntryOf(o)->HE_size + 2);
	}
	HandleEntryOf(sb)->HE_otherInfo = mh;
	HandleEntryOf(sb)->HE_size = id;
	HandleEntryOf(sb)->HE_next = c->GC_savedBlocks;
	c->GC_savedBlocks = sb;
    }
    GeodeUnlock();
    ((LMemBlockHeader *) MemLock(mh))->LMBH_flags |= LMF_DETACHABLE;
    MemUnlock(mh);
}

static void RemoveFromSavedList(MemHandle mh)
{
    GeodeCore *c;
    Handle *p;

    GeodeLock();
    c = GeodeCoreOf(MemOwner(mh));
    if (c)
	for (p = &c->GC_savedBlocks; *p; p = &HandleEntryOf(*p)->HE_next)
	    if (HandleEntryOf(*p)->HE_otherInfo == mh) {
		Handle sb = *p;
		word id = (word) HandleEntryOf(sb)->HE_size;
		*p = HandleEntryOf(sb)->HE_next;
		HandleFree(sb);
		/* its VM block in the state file goes too */
		if (!(id & 1) && c->GC_vmHandle)
		    VMFree(c->GC_vmHandle, id);
		break;
	    }
    GeodeUnlock();
}

void ObjSaveBlock(MemHandle mh)
{
    ObjAddToSavedList(mh, 0);
    /* there is no other copy of the block in the state file */
    ((LMemBlockHeader *) MemLock(mh))->LMBH_flags |= LMF_DUPLICATED;
    MemUnlock(mh);
}

/* ---------------------------------------------------------------------
 * Duplicating
 * ------------------------------------------------------------------- */

/* the module data of a resource handle, and its number and flags */
const GocResource *GeodeResourceOf(MemHandle mh, word *resf)
{
    GeodeHandle owner = MemOwner(mh);
    sdword res = GeodeHandleToResource(owner, mh);
    const GocResource *r;

    if (res < 0 || res == GOCR_PROCESS_RES)
	KernelFatal(OBJ_DUPLICATE_NOT_A_RESOURCE);
    r = GeodeResourceImage(owner, (word) res, resf);
    if (!r)
	KernelFatal(OBJ_DUPLICATE_NOT_A_RESOURCE);
    return r;
}

void GeodeDupFlags(word resf, HeapFlags *hf, HeapAllocFlags *haf)
{
    /* a copy cannot be discarded: it is not in the geode */
    *hf = HF_SWAPABLE;
    if (resf & RESF_SHARED)
	*hf |= HF_SHARABLE;
    *haf = 0;
    if (resf & RESF_UI)
	*haf |= HAF_UI;
    if (resf & RESF_OBJECT)
	*haf |= HAF_OBJECT_RESOURCE;
}

/* the thread to run the copy (DetermineBurdenThreadForDuplicatedResource):
 * 0 the running thread; -1 the source's: its process's first thread
 * becomes the new owner's, its process's UI thread the new owner's UI
 * thread (the asm's -2 without one; Port32: its first thread) */
static ThreadHandle BurdenThread(MemHandle src, word resf, GeodeHandle owner,
				 ThreadHandle burden)
{
    GeodeCore *sc, *oc;
    ThreadHandle t, first;

    if (!burden)
	return KernelThisThread();
    if (burden != (ThreadHandle) -1)
	return burden;
    t = (ThreadHandle) MemGetInfo(src, MGIT_OTHER_INFO);
    sc = GeodeCoreOf(MemOwner(src));
    oc = GeodeCoreOf(owner);
    if (!sc || !oc)
	return t;
    first = (ThreadHandle) MemGetInfo(MemOwner(src), MGIT_OTHER_INFO);
    /* a resource of a library (it has no thread: the asm has "process-run"
     * and "ui-run" for those, which Port32 runs on the global UI thread):
     * the new owner's UI thread or first thread */
    if (!first) {
	ThreadHandle o1 = (ThreadHandle) MemGetInfo(owner, MGIT_OTHER_INFO);

	if ((resf & RESF_UI) && oc->GC_uiThread)
	    return oc->GC_uiThread;
	if (!(resf & RESF_UI) && o1)
	    return o1;
	return t;
    }
    if (t == first)
	t = (ThreadHandle) MemGetInfo(owner, MGIT_OTHER_INFO);
    else if (sc->GC_uiThread && t == sc->GC_uiThread)
	t = oc->GC_uiThread ? oc->GC_uiThread
	    : (ThreadHandle) MemGetInfo(owner, MGIT_OTHER_INFO);
    return t;
}

/* both geodes run the same module (instances of one application) */
static Boolean SameGeode(GeodeHandle a, GeodeHandle b)
{
    GeodeCore *ca, *cb;
    Boolean same;

    GeodeLock();
    ca = GeodeCoreOf(a);
    cb = GeodeCoreOf(b);
    same = ca && cb && memcmp(ca->GC_name, cb->GC_name,
			      sizeof(ca->GC_name)) == 0;
    GeodeUnlock();
    return same;
}

MemHandle ObjDuplicateResource(MemHandle blockToDup, GeodeHandle owner,
			       ThreadHandle burdenThread)
{
    GeodeHandle srcOwner = MemOwner(blockToDup);
    word resf;
    const GocResource *r = GeodeResourceOf(blockToDup, &resf);
    HeapFlags hf;
    HeapAllocFlags haf;
    MemHandle mh;
    ObjLMemBlockHeader *h;

    if (((const LMemBlockHeader *) r->GR_header)->LMBH_lmemType !=
	LMEM_TYPE_OBJ_BLOCK)
	KernelFatal(OBJ_DUPLICATE_BLOCK_REQUIRES_AN_OBJECT_BLOCK);
    if (!owner)
	owner = GeodeGetProcessHandle();
    else if (owner == (GeodeHandle) -1)
	owner = srcOwner;
    burdenThread = BurdenThread(blockToDup, resf, owner, burdenThread);

    /* relocated for the template's owner, or the new one if it runs the
     * same geode */
    GeodeDupFlags(resf, &hf, &haf);
    mh = LMemCreateResourceBlock(r, SameGeode(srcOwner, owner) ? owner
							       : srcOwner,
				 hf, haf);
    if (!mh)
	return 0;
    h = MemLock(mh);
    h->OLMBH_header.LMBH_flags =
	(h->OLMBH_header.LMBH_flags | LMF_DUPLICATED) & ~LMF_IN_RESOURCE;
    h->OLMBH_resourceSize = h->OLMBH_header.LMBH_blockSize;
    MemUnlock(mh);
    MemModifyOtherInfo(mh, burdenThread);
    ObjRelocateResourceChunks(mh, r);
    ObjRelocateObjBlock(mh, VMRT_RELOCATE_FROM_RESOURCE);
    HandleEntryOf(mh)->HE_owner = owner;

    h = MemLock(mh);
    if (h->OLMBH_header.LMBH_flags & LMF_DETACHABLE) {
	MemUnlock(mh);
	ObjAddToSavedList(mh, 0);
    } else
	MemUnlock(mh);
    return mh;
}

void ObjFreeDuplicate(MemHandle mh)
{
    LMemBlockHeader *h = MemLock(mh);
    Boolean saved = (h->LMBH_flags & LMF_DETACHABLE) != 0;

    MemUnlock(mh);
    if (saved)
	RemoveFromSavedList(mh);
    MemFree(mh);
}

VMBlockHandle ObjMapSavedToState(MemHandle mh)
{
    GeodeCore *c;
    Handle sb;
    VMBlockHandle vb = 0;

    GeodeLock();
    c = GeodeCoreOf(MemOwner(mh));
    for (sb = c ? c->GC_savedBlocks : 0; sb; sb = HandleEntryOf(sb)->HE_next)
	if (HandleEntryOf(sb)->HE_otherInfo == mh) {
	    vb = (VMBlockHandle) HandleEntryOf(sb)->HE_size;
	    break;
	}
    GeodeUnlock();
    return vb;
}

MemHandle ObjMapStateToSaved(VMBlockHandle vmbh, GeodeHandle gh)
{
    GeodeCore *c;
    Handle sb;
    MemHandle mh = 0;

    GeodeLock();
    c = GeodeCoreOf(gh ? gh : ObjCurProcess());
    for (sb = c ? c->GC_savedBlocks : 0; sb; sb = HandleEntryOf(sb)->HE_next)
	if ((VMBlockHandle) HandleEntryOf(sb)->HE_size == vmbh) {
	    mh = (MemHandle) HandleEntryOf(sb)->HE_otherInfo;
	    break;
	}
    GeodeUnlock();
    return mh;
}
