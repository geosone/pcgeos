/*
 * malloc_asm.c -- after malloc_asm.asm: _Malloc, _Free and _ReAlloc, the
 * heap of malloc(), calloc(), realloc() and free() (stdlib.h).
 *
 * As in the asm, each geode has its own malloc heap, kept in two lists
 * whose handles are in the geode's private data (ansic.h):
 *
 *   - small allocations (up to MALLOC_LARGE_THRESHOLD bytes) are chunks
 *     of fixed LMem blocks of MALLOC_SMALL_BLOCK_SIZE bytes made with
 *     LMF_NO_HANDLES, so a chunk never moves and is named by its offset;
 *     a block that becomes empty is freed;
 *   - large allocations are a fixed block each, with the block's handle
 *     in its first bytes and the caller's data after it.
 *
 * Each list is a block of handles: a count, then the slots (0 = empty),
 * grown by SLOT_INCREMENT slots.
 *
 * Port32 differences (Port32/ABI.md):
 *   - the handles are 32 bits: the lists hold dwords, the private data
 *     two words per list;
 *   - a large block's data starts at LARGE_BLOCK_OFFSET = 8 (the handle
 *     and padding: malloc'd memory is 8-aligned, as LMem chunks are);
 *   - the asm told large from small blocks by the pointer's offset in its
 *     segment (2 for a large block).  Here a pointer is small if it lies
 *     in one of the geode's small heaps, large otherwise;
 *   - sizes stay words: more than 64K less the header fails (NULL).
 */
#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <geode.h>
#include <ec.h>
#include <Ansi/stdlib.h>
#include "ansic.h"
#include "ansicErrors.h"

#define SLOT_INCREMENT		8
#define MALLOC_LARGE_THRESHOLD	511
#define MALLOC_SMALL_BLOCK_SIZE	1024
#define LARGE_BLOCK_OFFSET	8

/* a list block: the number of slots, then the slots */
typedef struct {
    dword	ML_count;
    Handle	ML_slots[1];
} MallocList;

/* the free space of an empty small heap (the same for all) */
static word emptyFree;

/* a block allocated for the geode `owner' (0: the current process) */
static MemHandle MemAllocSetOwnerOrDefault(GeodeHandle owner, word size,
					   HeapFlags hf, HeapAllocFlags haf)
{
    if (owner)
	return MemAllocSetOwner(owner, size, hf, haf);
    return MemAlloc(size, hf, haf);
}

static MemHandle MemAllocFixed(GeodeHandle owner, word size)
{
    return MemAllocSetOwnerOrDefault(owner, size, HF_FIXED | HF_SHARABLE, 0);
}

/* Add `h' to the list at `which' of the geode's private data: TRUE if
 * that failed (the asm: carry set) */
static Boolean AddHandleToMallocList(GeodeHandle gh, word which, Handle h)
{
    MemHandle list = AnsiCPrivReadHandle(gh, which);
    MallocList *l;
    dword i;

    if (!list) {
	list = MemAllocSetOwnerOrDefault(gh, sizeof(dword) +
					 SLOT_INCREMENT * sizeof(Handle),
					 HF_DYNAMIC | HF_SHARABLE,
					 HAF_ZERO_INIT);
	if (!list)
	    return TRUE;
	l = MemLock(list);
	l->ML_count = SLOT_INCREMENT;
	MemUnlock(list);
	if (!AnsiCPrivWriteHandle(gh, which, list)) {
	    MemFree(list);
	    return TRUE;
	}
    }
    l = MemLock(list);
    for (;;) {
	for (i = 0; i < l->ML_count; i++)
	    if (!l->ML_slots[i]) {
		l->ML_slots[i] = h;
		MemUnlock(list);
		return FALSE;
	    }
	/* no empty slot: room for SLOT_INCREMENT more */
	if (!MemReAlloc(list, (word) (sizeof(dword) + (l->ML_count +
						       SLOT_INCREMENT) *
					      sizeof(Handle)),
			HAF_ZERO_INIT)) {
	    MemUnlock(list);
	    return TRUE;
	}
	l = MemDeref(list);
	l->ML_count += SLOT_INCREMENT;
    }
}

static void RemoveHandleFromMallocList(GeodeHandle gh, word which, Handle h)
{
    MemHandle list = AnsiCPrivReadHandle(gh, which);
    MallocList *l;
    dword i;

    EC_ERROR_IF(!list, FREE_CALLED_BEFORE_MALLOC);
    if (!list)
	return;
    l = MemLock(list);
    for (i = 0; i < l->ML_count && l->ML_slots[i] != h; i++)
	;
    EC_ERROR_IF(i == l->ML_count, HANDLE_NOT_FOUND_IN_LIST_OF_MALLOC_BLOCKS);
    if (i < l->ML_count)
	l->ML_slots[i] = 0;
    MemUnlock(list);
}

#if ERROR_CHECK
/* the number of small heaps with nothing in them */
static word ECCountFreeBlocksOnMallocList(GeodeHandle gh)
{
    MemHandle list = AnsiCPrivReadHandle(gh, MALLOC_SMALL_LIST);
    MallocList *l;
    dword i;
    word n = 0;

    EC_ERROR_IF(!list, FREE_CALLED_BEFORE_MALLOC);
    if (!list)
	return 0;
    l = MemLock(list);
    for (i = 0; i < l->ML_count; i++)
	if (l->ML_slots[i] &&
	    ((LMemBlockHeader *) MemDeref(l->ML_slots[i]))->LMBH_totalFree ==
	    emptyFree)
	    n++;
    MemUnlock(list);
    return n;
}
#endif

/* `size' bytes in one of the geode's small heaps, NULL if none has room */
static void *AllocInSmallList(GeodeHandle gh, word size)
{
    MemHandle list = AnsiCPrivReadHandle(gh, MALLOC_SMALL_LIST);
    MallocList *l;
    void *p = NULL;
    dword i;

    if (!list)
	return NULL;
    l = MemLock(list);
    for (i = 0; i < l->ML_count; i++) {
	MemHandle mh = l->ML_slots[i];
	ChunkHandle ch;

	if (!mh)
	    continue;
	ch = LMemAlloc(mh, size);
	if (ch) {
	    p = (byte *) MemDeref(mh) + ch;
	    break;
	}
    }
    MemUnlock(list);
    return p;
}

/* the small heap of the geode that holds `p', 0 if none */
static MemHandle SmallBlockOf(GeodeHandle gh, const void *p)
{
    MemHandle list = AnsiCPrivReadHandle(gh, MALLOC_SMALL_LIST), found = 0;
    MallocList *l;
    dword i;

    if (!list)
	return 0;
    l = MemLock(list);
    for (i = 0; i < l->ML_count; i++) {
	MemHandle mh = l->ML_slots[i];
	const byte *b;

	if (!mh)
	    continue;
	b = MemDeref(mh);
	if ((const byte *) p > b && (const byte *) p <
	    b + ((const LMemBlockHeader *) b)->LMBH_blockSize) {
	    found = mh;
	    break;
	}
    }
    MemUnlock(list);
    return found;
}

void *_pascal _Malloc(word blockSize, GeodeHandle geodeHan, word zinit)
{
    MemHandle mh;
    byte *b;
    void *p;

    EC_ERROR_IF(blockSize == 0, GEO_MALLOC_PASSED_SIZE_OF_ZERO);
    if (blockSize == 0 || blockSize > 0xffffu - LARGE_BLOCK_OFFSET)
	return NULL;
    if (blockSize <= MALLOC_LARGE_THRESHOLD) {
	/* a chunk in one of the small heaps, or in a new one */
	p = AllocInSmallList(geodeHan, (word) blockSize);
	if (!p) {
	    ChunkHandle ch;

	    mh = MemAllocFixed(geodeHan, MALLOC_SMALL_BLOCK_SIZE);
	    if (!mh)
		return NULL;
	    LMemInitHeap(mh, LMEM_TYPE_GENERAL,
			 LMF_NO_HANDLES | LMF_NO_ENLARGE | LMF_RETURN_ERRORS,
			 sizeof(LMemBlockHeader), 0,
			 MALLOC_SMALL_BLOCK_SIZE - sizeof(LMemBlockHeader));
	    b = MemDeref(mh);
	    if (!emptyFree)
		emptyFree = ((LMemBlockHeader *) b)->LMBH_totalFree;
	    ch = LMemAlloc(mh, (word) blockSize);
	    EC_ERROR_IF(!ch, COULD_NOT_ALLOC_BLOCK_WHEN_THERE_SHOULD_BE_ROOM_FOR_IT);
	    if (!ch || AddHandleToMallocList(geodeHan, MALLOC_SMALL_LIST, mh)) {
		MemFree(mh);
		return NULL;
	    }
	    p = (byte *) MemDeref(mh) + ch;
	}
    } else {
	/* a fixed block of its own, its handle at the start */
	mh = MemAllocFixed(geodeHan, (word) (blockSize + LARGE_BLOCK_OFFSET));
	if (!mh)
	    return NULL;
	b = MemDeref(mh);
	*(MemHandle *) b = mh;
	if (AddHandleToMallocList(geodeHan, MALLOC_LARGE_LIST, mh)) {
	    MemFree(mh);
	    return NULL;
	}
	p = b + LARGE_BLOCK_OFFSET;
    }
    if (zinit) {
	byte *z = p;
	word i;

	for (i = 0; i < blockSize; i++)
	    z[i] = 0;
    }
    return p;
}

void _pascal _Free(void *blockPtr, GeodeHandle geodeHan)
{
    MemHandle mh;
    byte *b;

    EC_ERROR_IF(!blockPtr, NULL_PTR_PASSED_TO_GEO_FREE);
    if (!blockPtr)
	return;
    mh = SmallBlockOf(geodeHan, blockPtr);
    if (!mh) {
	/* a large block: remove it from the list and free it */
	b = (byte *) blockPtr - LARGE_BLOCK_OFFSET;
	mh = *(MemHandle *) b;
	RemoveHandleFromMallocList(geodeHan, MALLOC_LARGE_LIST, mh);
	MemFree(mh);
	return;
    }
    /* a small one: free the chunk; an empty heap goes */
    b = MemDeref(mh);
    LMemFree(ConstructOptr(mh, (ChunkHandle) ((byte *) blockPtr - b)));
    if (((LMemBlockHeader *) b)->LMBH_totalFree != emptyFree)
	return;
#if ERROR_CHECK
    EC_ERROR_IF(ECCountFreeBlocksOnMallocList(geodeHan) > 1,
		MORE_THAN_ONE_FREE_MALLOC_BLOCK);
#endif
    RemoveHandleFromMallocList(geodeHan, MALLOC_SMALL_LIST, mh);
    MemFree(mh);
}

void *_pascal _ReAlloc(void *blockPtr, word newSize, GeodeHandle geodeHan)
{
    MemHandle mh;
    byte *b;
    void *p;
    word oldSize;

    if (!blockPtr)
	return _Malloc(newSize, geodeHan, 0);
    if (newSize == 0) {
	_Free(blockPtr, geodeHan);
	return NULL;
    }
    if (newSize > 0xffffu - LARGE_BLOCK_OFFSET)
	return NULL;
    mh = SmallBlockOf(geodeHan, blockPtr);
    if (!mh) {
	/* a large block: resize it (it may move) */
	mh = *(MemHandle *) ((byte *) blockPtr - LARGE_BLOCK_OFFSET);
	if (!MemReAlloc(mh, (word) (newSize + LARGE_BLOCK_OFFSET), 0))
	    return NULL;
	return (byte *) MemDeref(mh) + LARGE_BLOCK_OFFSET;
    }
    /* a small one: resize the chunk where it is, or move it to a new
     * one (the asm's LMemReAlloc moved it within its heap) */
    b = MemDeref(mh);
    {
	optr o = ConstructOptr(mh, (ChunkHandle) ((byte *) blockPtr - b));

	if (!LMemReAlloc(o, newSize))
	    return blockPtr;
	oldSize = LMemGetChunkSize(o);
    }
    EC_ERROR_IF(oldSize >= newSize, LMEM_REALLOC_FAILED_WHEN_MAKING_CHUNK_SMALLER);
    p = _Malloc(newSize, geodeHan, 0);
    if (!p)
	return NULL;
    {
	const byte *s = blockPtr;
	byte *d = p;
	word i;

	for (i = 0; i < oldSize && i < newSize; i++)
	    d[i] = s[i];
    }
    _Free(blockPtr, geodeHan);
    return p;
}
