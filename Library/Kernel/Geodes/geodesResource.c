/*
 * geodesResource.c -- the resource handles of geodes.
 *
 * Unrelocated optrs in resources hold the resource number (Port32/ABI.md
 * section 4); object relocation turns it into the handle of that
 * resource of the block's owner, and back.  GeodeLoad registers the
 * handles of a geode it loads (GM_resourceHandles, geodesLoad.c); tests
 * that build resources without a geode module register theirs.
 */
#include "kernelC.h"
#include "geodesMacro.h"
#include "geosmod.h"
#include <vm.h>
#include <string.h>

#define MAX_GEODES	32

static struct {
    GeodeHandle		gh;
    const Handle	*handles;
    word		count;
} geodes[MAX_GEODES];

void GeodeSetResourceHandles(GeodeHandle gh, const Handle *handles,
			     word count)
{
    int i, free = -1;

    for (i = 0; i < MAX_GEODES; i++) {
	if (geodes[i].gh == gh) {
	    free = i;
	    break;
	}
	if (!geodes[i].gh && free < 0)
	    free = i;
    }
    if (free < 0)
	KernelFatal(HANDLE_TABLE_FULL);
    geodes[free].gh = handles ? gh : 0;
    geodes[free].handles = handles;
    geodes[free].count = count;
}

static int Find(GeodeHandle gh)
{
    int i;

    for (i = 0; i < MAX_GEODES; i++)
	if (gh && geodes[i].gh == gh)
	    return i;
    return -1;
}

Handle GeodeResourceHandle(GeodeHandle gh, word res)
{
    int i = Find(gh);

    if (i < 0)
	return 0;
    if (res == GOCR_PROCESS_RES)
	res = 0;
    return res < geodes[i].count ? geodes[i].handles[res] : 0;
}

/* the number of resources (entries) of `gh' */
word GeodeResourceCount(GeodeHandle gh)
{
    int i = Find(gh);

    return i < 0 ? 0 : geodes[i].count;
}

sdword GeodeHandleToResource(GeodeHandle gh, Handle h)
{
    int i = Find(gh);
    word r;

    if (i < 0 || !h)
	return -1;
    for (r = 0; r < geodes[i].count; r++)
	if (geodes[i].handles[r] == h)
	    return r ? r : GOCR_PROCESS_RES;
    return -1;
}

/* SubstituteRunningThread (geodesProcess.asm): the "ui-object"
 * resources (HAF_UI) of `gh' that `from' runs are run by `to'; the
 * number of them.  The asm loader left -2 in them for the UI thread to
 * come; Port32: the first thread runs them until it is there (and again
 * once it is gone), so a resource never names a thread that is not. */
word GeodeSubstituteUIThread(GeodeHandle gh, ThreadHandle from,
			     ThreadHandle to)
{
    int i = Find(gh);
    word r, n = 0;

    if (i < 0)
	return 0;
    for (r = 1; r < geodes[i].count; r++) {
	HandleEntry *he = HandleEntryPeek(geodes[i].handles[r]);

	if (he && he->HE_type == HT_MEM &&
	    (he->HE_allocFlags & (HAF_UI | HAF_OBJECT_RESOURCE)) ==
	    (HAF_UI | HAF_OBJECT_RESOURCE) &&
	    (ThreadHandle) he->HE_otherInfo == from) {
	    he->HE_otherInfo = to;
	    n++;
	}
    }
    return n;
}

/* exported entry `entryNumber' of a library (.gp order) */
void *ProcGetLibraryEntry(GeodeHandle library, word entryNumber)
{
    GeodeCore *c;
    const void *a = NULL;

    GeodeLock();
    c = GeodeCoreOf(library);
    if (!c)
	KernelFatal(GEODE_NOT_LOADED);
    if (entryNumber < INFO(c)->GM_exportCount)
	a = INFO(c)->GM_exports[entryNumber].GME_address;
    GeodeUnlock();
    return (void *) a;
}

/* the first thread of a process (HM_otherInfo of its core block) */
ThreadHandle ProcInfo(GeodeHandle gh)
{
    return (ThreadHandle) MemEntryOf(gh)->HE_otherInfo;
}

/* a new block with the contents of resource `mh' as the geode holds
 * them, owned by the resource's owner, not relocated */
MemHandle GeodeDuplicateResource(MemHandle mh)
{
    word resf;
    const GocResource *r = GeodeResourceOf(mh, &resf);
    HeapFlags hf;
    HeapAllocFlags haf;

    GeodeDupFlags(resf, &hf, &haf);
    return LMemCreateResourceBlock(r, MemOwner(mh), hf, haf);
}

/* the discarded resource `mh' loaded again from its geode, relocated
 * (the LoadResourceData of a discarded block's lock in the asm: an
 * object block discarded by MSG_PROCESS_OBJ_BLOCK_DISCARD is the
 * resource as the geode holds it then); FALSE if it is not a resource
 * of its owner, or there is no memory */
Boolean GeodeReloadResource(MemHandle mh)
{
    GeodeHandle owner = MemOwner(mh);
    sdword res = GeodeHandleToResource(owner, mh);
    const GocResource *r;
    word resf;

    if (res < 2)
	return FALSE;
    r = GeodeResourceImage(owner, (word) res, &resf);
    if (!r || !LMemReloadResourceBlock(mh, r))
	return FALSE;
    ObjRelocateResourceChunks(mh, r);
    if (resf & RESF_OBJECT)
	ObjRelocateObjBlock(mh, VMRT_RELOCATE_FROM_RESOURCE);
    return TRUE;
}

/* Port32: the exported entry of a library by its name (.gp export or
 * "as" name), NULL if it has none.  The asm read such data (the header
 * of a translation library, say) from the geode file, which on Port32
 * is a host module. */
const void *LibrarySymbol(GeodeHandle lib, const char *name);

void *GeodeFindExport(GeodeHandle gh, const char *name)
{
    const void *a;

    GeodeLock();
    if (!GeodeCoreOf(gh))
	KernelFatal(GEODE_NOT_LOADED);
    a = LibrarySymbol(gh, name);
    GeodeUnlock();
    return (void *) a;
}
