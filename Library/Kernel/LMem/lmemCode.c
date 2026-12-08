/*
 * lmemCode.c -- local memory heaps of the C kernel (CInclude/lmem.h;
 * after lmemCode.asm).
 *
 * An LMem block, as the asm kernel has it:
 *
 *   header         LMemBlockHeader (or a larger one: ObjLMemBlockHeader)
 *   handle table   at LMBH_offset, LMBH_nHandles words; a chunk handle is
 *                  the offset of its entry.  Entry 0: free handle,
 *                  LMEM_NOMEM_HANDLE: chunk without data, else the offset of the
 *                  chunk's data.
 *   heap           chunks, each a size word (data size + 2) right before
 *                  its data.
 *
 * Port32 differences: chunk data is aligned to 8 (objects hold pointers
 * and 64-bit optrs), so every chunk occupies a multiple of 8 bytes
 * including its size word, and the heap starts where the first chunk's
 * data is 8-aligned.  A free chunk's size word is its whole slot; free
 * chunks are linked through their first word (LMBH_freeList), sorted by
 * address, and merged with free neighbours.  Blocks stay below 64K.
 *
 * Chunks move inside the block (compaction) and the block may move when
 * it grows: after LMemAlloc, LMemReAlloc, LMemInsertAt the caller
 * dereferences again, as in the asm kernel.  The block must not be
 * swapped out (it cannot be in Port32) but need not be locked.
 *
 * LMF_NO_HANDLES (the ANSI C library's malloc heaps): there is no handle
 * table; a chunk is named by the offset of its data, so chunks never
 * move: no compaction, and LMemReAlloc only resizes in place (it fails,
 * TRUE, where the asm moved the chunk and returned its new offset in a
 * register the C interface does not have; Port32/ABI.md).
 *
 * Not yet: LMemSplitBlock, object block relocation (the object system
 * does that).
 */
#include "kernelC.h"
#include "lmemMacros.h"
#include "ghal.h"

#include <object.h>
#include <stdlib.h>
#include <string.h>

/* offset of the first chunk's size word */
static dword HeapStart(const byte *b)
{
    dword tableEnd = LMEM_HDR(b)->LMBH_offset + 2u * LMEM_HDR(b)->LMBH_nHandles;
    return RoundUp(tableEnd + 2) - 2;
}

/* bytes a chunk occupies, from its data offset */
static dword SlotOf(const byte *b, word data)
{
    return RoundUp((dword) LMEM_WORD(b, data - 2));
}

byte *LMemBlockOf(MemHandle mh)
{
    HandleEntry *he = MemEntryOf(mh);
    byte *b = he->HE_addr;

    if (!b || !(he->HE_flags & HF_LMEM))
	KernelFatal(NOT_LMEM_HANDLE);
    return b;
}

/* the handle table entry of a chunk handle in use */
word *LMemEntryOf(byte *b, ChunkHandle ch)
{
    LMemBlockHeader *h = LMEM_HDR(b);

    if (ch < h->LMBH_offset)
	KernelFatal(LMEM_HANDLE_BEFORE_HANDLE_TABLE);
    if (ch >= h->LMBH_offset + 2u * h->LMBH_nHandles)
	KernelFatal(LMEM_HANDLE_BEYOND_HANDLE_TABLE);
    if ((ch - h->LMBH_offset) & 1)
	KernelFatal(LMEM_CHUNK_HANDLE_AT_ODD_ADDRESS);
    if (LMEM_WORD(b, ch) == 0)
	KernelFatal(ILLEGAL_HANDLE);	/* freed chunk */
    return &LMEM_WORD(b, ch);
}

/* LMF_NO_HANDLES: a chunk is the offset of its data */
static int NoHandles(const byte *b)
{
    return (LMEM_HDR(b)->LMBH_flags & LMF_NO_HANDLES) != 0;
}

/* the data offset of chunk `ch' (LMEM_NOMEM_HANDLE: none) */
word LMemDataOf(byte *b, ChunkHandle ch)
{
    if (NoHandles(b)) {
	if (ch < HeapStart(b) + 2 || ch >= LMEM_HDR(b)->LMBH_blockSize)
	    KernelFatal(ILLEGAL_HANDLE);
	return ch;
    }
    return *LMemEntryOf(b, ch);
}

/* ---------------------------------------------------------------------
 * Free chunks
 * ------------------------------------------------------------------- */

/* give [data - 2, data - 2 + slot) back, merging with its neighbours */
static void FreeSlot(byte *b, word data, dword slot)
{
    LMemBlockHeader *h = LMEM_HDR(b);
    word *link = &h->LMBH_freeList, prev = 0;

    LMEM_WORD(b, data - 2) = (word) slot;
    while (*link && *link < data) {
	prev = *link;
	link = &LMEM_WORD(b, *link);
    }
    LMEM_WORD(b, data) = *link;			/* insert, sorted */
    *link = data;
    h->LMBH_totalFree += (word) slot;
    /* merge with the next one */
    if (LMEM_WORD(b, data) && data + slot == LMEM_WORD(b, data)) {
	word next = LMEM_WORD(b, data);
	slot += LMEM_WORD(b, next - 2);
	LMEM_WORD(b, data) = LMEM_WORD(b, next);
	LMEM_WORD(b, data - 2) = (word) slot;
    }
    /* merge into the previous one */
    if (prev && prev + (dword) LMEM_WORD(b, prev - 2) == data) {
	LMEM_WORD(b, prev - 2) = (word) (LMEM_WORD(b, prev - 2) + slot);
	LMEM_WORD(b, prev) = LMEM_WORD(b, data);
    }
}

/* take `need' bytes from the free chunk at *link (its slot >= need) */
static word TakeFree(byte *b, word *link, dword need)
{
    word data = *link;
    dword slot = LMEM_WORD(b, data - 2);

    *link = LMEM_WORD(b, data);
    LMEM_HDR(b)->LMBH_totalFree -= (word) slot;
    if (slot > need)
	FreeSlot(b, (word) (data + need), slot - need);
    return data;
}

/* Move all chunks to the start of the heap, in address order; the free
 * space becomes one chunk at the end. */
static int CompareDwords(const void *x, const void *y)
{
    dword a = *(const dword *) x, c = *(const dword *) y;
    return a < c ? -1 : a > c;
}

static void Compact(byte *b)
{
    LMemBlockHeader *h = LMEM_HDR(b);
    word n = h->LMBH_nHandles, i, count = 0;
    dword pos = HeapStart(b), end = h->LMBH_blockSize;
    word *table = &LMEM_WORD(b, h->LMBH_offset);
    dword *order;

    if (h->LMBH_freeList == 0)
	return;				/* nothing to gain */
    order = ghal_mem_alloc(n ? n * sizeof(dword) : 1, 0);
    if (!order)
	return;				/* compaction is only an optimization */
    for (i = 0; i < n; i++)
	if (table[i] != 0 && table[i] != LMEM_NOMEM_HANDLE)
	    order[count++] = ((dword) table[i] << 16) | i;
    qsort(order, count, sizeof(dword), CompareDwords);
    for (i = 0; i < count; i++) {
	word v = (word) (order[i] >> 16), idx = (word) order[i];
	dword slot = SlotOf(b, v);
	if (v - 2u != pos)
	    memmove(b + pos, b + v - 2, slot);
	table[idx] = (word) (pos + 2);
	pos += slot;
    }
    ghal_mem_free(order);
    h->LMBH_freeList = 0;
    h->LMBH_totalFree = 0;
    if (pos < end)
	FreeSlot(b, (word) (pos + 2), end - pos);
}

/* ---------------------------------------------------------------------
 * Getting space
 * ------------------------------------------------------------------- */

/* Resize the block by `delta' bytes at its end (a multiple of 8, may be
 * negative); the new space is not entered anywhere.  0 if it cannot. */
static byte *ResizeBlock(MemHandle mh, sdword delta)
{
    byte *b = LMemBlockOf(mh);
    dword size = LMEM_HDR(b)->LMBH_blockSize + delta;

    if (delta > 0 && ((LMEM_HDR(b)->LMBH_flags & LMF_NO_ENLARGE) ||
		      size > LMEM_MAX_BLOCK))
	return NULL;
    if (MemReAlloc(mh, (word) size, 0) == 0)
	return NULL;
    b = MemDeref(mh);
    LMEM_HDR(b)->LMBH_blockSize = (word) size;
    return b;
}

/* a free chunk of at least `need' bytes (slot size), first fit */
static word *FindFree(byte *b, dword need)
{
    word *link = &LMEM_HDR(b)->LMBH_freeList;

    while (*link) {
	if (LMEM_WORD(b, *link - 2) >= need)
	    return link;
	link = &LMEM_WORD(b, *link);
    }
    return NULL;
}

/* Space for a chunk of `size' bytes: the data offset (size word set), 0
 * if there is none.  May compact the heap and move the block. */
static word AllocSpace(MemHandle mh, word size)
{
    byte *b = LMemBlockOf(mh);
    dword need = RoundUp((dword) size + 2);
    word *link, data;

    link = FindFree(b, need);
    if (!link && LMEM_HDR(b)->LMBH_totalFree >= need && !NoHandles(b)) {
	Compact(b);
	link = FindFree(b, need);
    }
    if (!link) {
	/* grow: what the last free chunk (at the end) lacks, and some */
	dword have = 0, grow;
	word f;
	for (f = LMEM_HDR(b)->LMBH_freeList; f; f = LMEM_WORD(b, f))
	    if (f - 2u + LMEM_WORD(b, f - 2) == LMEM_HDR(b)->LMBH_blockSize)
		have = LMEM_WORD(b, f - 2);
	grow = need - have + LMEM_MIN_ALLOCATION_PADDING;
	if (LMEM_HDR(b)->LMBH_blockSize + grow > LMEM_MAX_BLOCK)
	    grow = need - have;
	{
	    dword oldEnd = LMEM_HDR(b)->LMBH_blockSize;
	    b = ResizeBlock(mh, (sdword) grow);
	    if (!b)
		return 0;
	    FreeSlot(b, (word) (oldEnd + 2), grow);
	}
	link = FindFree(b, need);
	if (!link)
	    KernelFatal(CORRUPTED_LMEM_BLOCK);
    }
    data = TakeFree(b, link, need);
    LMEM_WORD(b, data - 2) = (word) (size + 2);
    return data;
}

/* add `count' handles (zero: free); moves the heap up */
static int MoreHandles(MemHandle mh, word count)
{
    byte *b = LMemBlockOf(mh);
    LMemBlockHeader *h = LMEM_HDR(b);
    dword oldStart = HeapStart(b), newStart, delta, oldEnd = h->LMBH_blockSize;
    word i, oldN = h->LMBH_nHandles, *table;

    h->LMBH_nHandles = (word) (oldN + count);
    newStart = HeapStart(b);
    h->LMBH_nHandles = oldN;
    delta = newStart - oldStart;
    if (delta) {
	b = ResizeBlock(mh, (sdword) delta);
	if (!b)
	    return 0;
	h = LMEM_HDR(b);
	memmove(b + newStart, b + oldStart, oldEnd - oldStart);
	table = &LMEM_WORD(b, h->LMBH_offset);
	for (i = 0; i < oldN; i++)
	    if (table[i] != 0 && table[i] != LMEM_NOMEM_HANDLE)
		table[i] = (word) (table[i] + delta);
	if (h->LMBH_freeList) {
	    word *link = &h->LMBH_freeList;
	    while (*link) {
		*link = (word) (*link + delta);
		link = &LMEM_WORD(b, *link);
	    }
	}
    }
    table = &LMEM_WORD(b, h->LMBH_offset);
    for (i = oldN; i < oldN + count; i++)
	table[i] = 0;
    h->LMBH_nHandles = (word) (oldN + count);
    /* the flags chunk has a byte per handle */
    if (h->LMBH_flags & LMF_HAS_FLAGS) {
	ChunkHandle fc = h->LMBH_offset;
	word old = LMemGetChunkSize(ConstructOptr(mh, fc));
	if (old < h->LMBH_nHandles &&
	    LMemReAlloc(ConstructOptr(mh, fc), h->LMBH_nHandles))
	    return 0;
	b = LMemBlockOf(mh);
	if (old < LMEM_HDR(b)->LMBH_nHandles)
	    memset(b + LMEM_WORD(b, fc) + old, 0, LMEM_HDR(b)->LMBH_nHandles - old);
    }
    return 1;
}

static void Failed(MemHandle mh)
{
    if (!(LMEM_HDR(LMemBlockOf(mh))->LMBH_flags & LMF_RETURN_ERRORS))
	KernelFatal(LMEM_CANNOT_ALLOCATE);
}

/* ---------------------------------------------------------------------
 * The API
 * ------------------------------------------------------------------- */

void LMemInitHeap(MemHandle mh, LMemType type, LocalMemoryFlags flags,
		  word lmemOffset, word numHandles, word freeSpace)
{
    byte *b;
    LMemBlockHeader *h;
    dword offset = (lmemOffset + 3u) & ~3u, start, size, i;

    if (offset < sizeof(LMemBlockHeader))
	offset = (sizeof(LMemBlockHeader) + 3u) & ~3u;
    start = RoundUp(offset + 2u * numHandles + 2) - 2;
    size = start + RoundUp(freeSpace ? freeSpace : LMEM_ALIGN);
    if (size > LMEM_MAX_BLOCK || !MemReAlloc(mh, (word) size, 0))
	KernelFatal(LMEM_CANNOT_ALLOCATE);
    MemModifyFlags(mh, HF_LMEM, 0);
    b = MemDeref(mh);
    h = LMEM_HDR(b);
    h->LMBH_handle = mh;
    h->LMBH_offset = (word) offset;
    h->LMBH_flags = flags;
    h->LMBH_lmemType = type;
    h->LMBH_blockSize = (word) size;
    h->LMBH_nHandles = numHandles;
    h->LMBH_freeList = 0;
    h->LMBH_totalFree = 0;
    for (i = 0; i < numHandles; i++)
	LMEM_WORD(b, offset + 2 * i) = 0;
    memset(b + offset + 2u * numHandles, 0, start - offset - 2u * numHandles);
    FreeSlot(b, (word) (start + 2), size - start);
    if ((flags & LMF_HAS_FLAGS) && numHandles) {
	/* handle 0: a byte of ObjChunkFlags per handle */
	word data = AllocSpace(mh, numHandles);
	if (!data)
	    KernelFatal(LMEM_CANNOT_ALLOCATE);
	b = MemDeref(mh);
	LMEM_WORD(b, offset) = data;
	memset(b + data, 0, numHandles);
    }
}

static ChunkHandle AllocHandle(MemHandle mh, word i, word chunkSize);

ChunkHandle LMemAlloc(MemHandle mh, word chunkSize)
{
    byte *b = LMemBlockOf(mh);
    LMemBlockHeader *h = LMEM_HDR(b);
    word i;

    if (NoHandles(b)) {
	/* the chunk is its data offset (0 would be no chunk) */
	word data = AllocSpace(mh, chunkSize);
	if (!data)
	    Failed(mh);
	return data;
    }

    for (i = 0; i < h->LMBH_nHandles; i++)
	if (LMEM_WORD(b, h->LMBH_offset + 2 * i) == 0)
	    break;
    if (i == h->LMBH_nHandles) {
	if (!MoreHandles(mh, LMEM_HANDLE_INCR)) {
	    Failed(mh);
	    return 0;
	}
    }
    return AllocHandle(mh, i, chunkSize);
}

/* LMemAllocHere: a chunk with the free handle `ch' (state, objectFile.c) */
ChunkHandle LMemAllocAt(MemHandle mh, ChunkHandle ch, word chunkSize)
{
    byte *b = LMemBlockOf(mh);
    LMemBlockHeader *h = LMEM_HDR(b);
    word i;

    if (ch < h->LMBH_offset || (ch - h->LMBH_offset) & 1)
	KernelFatal(LMEM_HANDLE_BEFORE_HANDLE_TABLE);
    i = (word) ((ch - h->LMBH_offset) / 2);
    if (i >= h->LMBH_nHandles &&
	!MoreHandles(mh, (word) (i + 1 - h->LMBH_nHandles))) {
	Failed(mh);
	return 0;
    }
    b = LMemBlockOf(mh);
    if (LMEM_WORD(b, ch) != 0)
	KernelFatal(CANNOT_ALLOCATE_CORRECT_CHUNK_HANDLE);
    return AllocHandle(mh, i, chunkSize);
}

static ChunkHandle AllocHandle(MemHandle mh, word i, word chunkSize)
{
    byte *b = LMemBlockOf(mh);
    LMemBlockHeader *h = LMEM_HDR(b);
    word data;
    ChunkHandle ch;

    ch = (ChunkHandle) (h->LMBH_offset + 2 * i);
    LMEM_WORD(b, ch) = LMEM_NOMEM_HANDLE;		/* taken, even while we compact */
    if (chunkSize) {
	data = AllocSpace(mh, chunkSize);
	b = LMemBlockOf(mh);
	if (!data) {
	    LMEM_WORD(b, ch) = 0;
	    Failed(mh);
	    return 0;
	}
	LMEM_WORD(b, ch) = data;
    }
    if (LMEM_HDR(b)->LMBH_flags & LMF_HAS_FLAGS)
	b[LMEM_WORD(b, LMEM_HDR(b)->LMBH_offset) + i] = 0;	/* no ObjChunkFlags */
    return ch;
}

void *LMemDeref(optr o)
{
    byte *b = LMemBlockOf(OptrToHandle(o));
    word v = LMemDataOf(b, OptrToChunk(o));

    return v == LMEM_NOMEM_HANDLE ? NULL : b + v;
}

void LMemFree(optr o)
{
    byte *b = LMemBlockOf(OptrToHandle(o));
    ChunkHandle ch = OptrToChunk(o);
    word *e, v;

    if (NoHandles(b)) {
	v = LMemDataOf(b, ch);
	FreeSlot(b, v, SlotOf(b, v));
	return;
    }
    e = LMemEntryOf(b, ch);
    v = *e;

    if (v != LMEM_NOMEM_HANDLE)
	FreeSlot(b, v, SlotOf(b, v));
    *e = 0;
    if (LMEM_HDR(b)->LMBH_flags & LMF_HAS_FLAGS)
	b[LMEM_WORD(b, LMEM_HDR(b)->LMBH_offset) + (ch - LMEM_HDR(b)->LMBH_offset) / 2] = 0;
}

/* TRUE if it failed (LMF_RETURN_ERRORS), as the asm C stub */
Boolean LMemReAlloc(optr o, word chunkSize)
{
    MemHandle mh = OptrToHandle(o);
    ChunkHandle ch = OptrToChunk(o);
    byte *b = LMemBlockOf(mh);
    word v = LMemDataOf(b, ch), data;
    dword slot, need = RoundUp((dword) chunkSize + 2);

    if (chunkSize == 0 && !NoHandles(b)) {
	if (v != LMEM_NOMEM_HANDLE)
	    FreeSlot(b, v, SlotOf(b, v));
	LMEM_WORD(b, ch) = LMEM_NOMEM_HANDLE;
	return FALSE;
    }
    if (v != LMEM_NOMEM_HANDLE) {
	slot = SlotOf(b, v);
	if (need <= slot) {			/* shrink or same slot */
	    LMEM_WORD(b, v - 2) = (word) (chunkSize + 2);
	    if (slot > need)
		FreeSlot(b, (word) (v + need), slot - need);
	    return FALSE;
	}
	/* grow into a free neighbour */
	{
	    word *link = &LMEM_HDR(b)->LMBH_freeList;
	    while (*link && *link < v + slot)
		link = &LMEM_WORD(b, *link);
	    if (*link == v + slot && slot + LMEM_WORD(b, *link - 2) >= need) {
		dword both = slot + LMEM_WORD(b, *link - 2);
		LMEM_HDR(b)->LMBH_totalFree -= LMEM_WORD(b, *link - 2);
		*link = LMEM_WORD(b, *link);
		LMEM_WORD(b, v - 2) = (word) (chunkSize + 2);
		if (both > need)
		    FreeSlot(b, (word) (v + need), both - need);
		return FALSE;
	    }
	}
    }
    /* LMF_NO_HANDLES: a chunk cannot move (its offset is its name) */
    if (NoHandles(b))
	return TRUE;
    /* somewhere else: the handle keeps the old chunk while we look, so
     * compaction moves it along */
    data = AllocSpace(mh, chunkSize);
    if (!data) {
	Failed(mh);
	return TRUE;
    }
    b = LMemBlockOf(mh);
    v = LMEM_WORD(b, ch);
    if (v != LMEM_NOMEM_HANDLE) {
	memcpy(b + data, b + v, LMEM_WORD(b, v - 2) - 2u);
	FreeSlot(b, v, SlotOf(b, v));
    }
    LMEM_WORD(b, ch) = data;
    return FALSE;
}

Boolean LMemInsertAt(optr o, word insertOffset, word insertCount)
{
    word size = LMemGetChunkSize(o);
    byte *p;

    if (insertOffset > size)
	KernelFatal(LMEM_BAD_INSERT_OFFSET);
    if (LMemReAlloc(o, (word) (size + insertCount)))
	return TRUE;
    p = LMemDeref(o);
    memmove(p + insertOffset + insertCount, p + insertOffset,
	    size - insertOffset);
    memset(p + insertOffset, 0, insertCount);
    return FALSE;
}

void LMemDeleteAt(optr o, word deleteOffset, word deleteCount)
{
    word size = LMemGetChunkSize(o);
    byte *p;

    if (deleteOffset > size)
	KernelFatal(LMEM_BAD_DELETE_OFFSET);
    if (deleteCount > size - deleteOffset)
	KernelFatal(LMEM_BAD_DELETE_SIZE);
    p = LMemDeref(o);
    if (p)
	memmove(p + deleteOffset, p + deleteOffset + deleteCount,
		size - deleteOffset - deleteCount);
    LMemReAlloc(o, (word) (size - deleteCount));
}

void LMemContract(MemHandle mh)
{
    byte *b = LMemBlockOf(mh);
    word f = 0;

    Compact(b);
    f = LMEM_HDR(b)->LMBH_freeList;		/* one chunk at the end, or none */
    if (f && LMEM_WORD(b, f - 2) > LMEM_ALIGN) {
	dword cut = LMEM_WORD(b, f - 2) - LMEM_ALIGN;	/* keep a minimal one */
	LMEM_WORD(b, f - 2) = LMEM_ALIGN;
	LMEM_HDR(b)->LMBH_totalFree = LMEM_ALIGN;
	ResizeBlock(mh, -(sdword) cut);
    }
}

/* ---------------------------------------------------------------------
 * Checking, resources
 * ------------------------------------------------------------------- */

void LMemValidate(MemHandle mh)
{
    byte *b = LMemBlockOf(mh);
    LMemBlockHeader *h = LMEM_HDR(b);
    dword start = HeapStart(b), end = h->LMBH_blockSize, total = 0, used = 0;
    word i, f, prev = 0;

    if (h->LMBH_handle != mh || end != MemGetInfo(mh, MGIT_SIZE) ||
	start > end || (end - start) % LMEM_ALIGN)
	KernelFatal(CORRUPTED_LMEM_BLOCK);
    for (f = h->LMBH_freeList; f; f = LMEM_WORD(b, f)) {
	dword slot = LMEM_WORD(b, f - 2);
	if (f <= prev || f - 2u < start || f - 2u + slot > end ||
	    slot % LMEM_ALIGN || slot == 0 ||
	    (prev && prev - 2u + LMEM_WORD(b, prev - 2) >= f - 2u))  /* unmerged */
	    KernelFatal(CORRUPTED_LMEM_BLOCK);
	total += slot;
	prev = f;
    }
    if (total != h->LMBH_totalFree)
	KernelFatal(CORRUPTED_LMEM_BLOCK);
    for (i = 0; i < h->LMBH_nHandles; i++) {
	word v = LMEM_WORD(b, h->LMBH_offset + 2 * i);
	if (v == 0 || v == LMEM_NOMEM_HANDLE)
	    continue;
	if (v % LMEM_ALIGN || v - 2u < start || v - 2u + SlotOf(b, v) > end)
	    KernelFatal(CORRUPTED_LMEM_BLOCK);
	used += SlotOf(b, v);
    }
    if (used + total != end - start)	/* no overlap, nothing lost */
	KernelFatal(CORRUPTED_LMEM_BLOCK);
}

/* the size of a block with resource `r' in it, and where its heap
 * starts */
static word ResourceBlockSize(const GocResource *r, dword *start)
{
    const LMemBlockHeader *src = r->GR_header;
    LMemBlockHeader tmp;
    dword size, i;

    if (r->GR_headerSize < sizeof(LMemBlockHeader) ||
	src->LMBH_offset < r->GR_headerSize ||
	src->LMBH_nHandles < r->GR_chunks)
	KernelFatal(CORRUPTED_LMEM_BLOCK);
    tmp = *src;
    *start = HeapStart((const byte *) &tmp);
    size = *start;
    for (i = 0; i < r->GR_chunks; i++) {
	dword n = r->GR_chunk[i].GC_size + r->GR_chunk[i].GC_size2;
	if (n)
	    size += RoundUp(n + 2);
    }
    size += LMEM_ALIGN;				/* a free chunk */
    if (size > LMEM_MAX_BLOCK)
	KernelFatal(LMEM_CANNOT_ALLOCATE);
    return (word) size;
}

/* resource `r' into block `mh' (`size' zeroed bytes, from
 * ResourceBlockSize) */
static void FillResourceBlock(MemHandle mh, const GocResource *r,
			      dword start, dword size)
{
    const LMemBlockHeader *src = r->GR_header;
    dword pos, i;
    byte *b = MemDeref(mh);

    memcpy(b, src, r->GR_headerSize);
    LMEM_HDR(b)->LMBH_handle = mh;
    LMEM_HDR(b)->LMBH_blockSize = (word) size;
    LMEM_HDR(b)->LMBH_freeList = 0;
    LMEM_HDR(b)->LMBH_totalFree = 0;
    pos = start;
    for (i = 0; i < r->GR_chunks; i++) {
	const GocChunk *c = &r->GR_chunk[i];
	dword n = c->GC_size + c->GC_size2;
	word *e = &LMEM_WORD(b, src->LMBH_offset + 2 * i);
	if (n == 0) {
	    *e = LMEM_NOMEM_HANDLE;
	    continue;
	}
	LMEM_WORD(b, pos) = (word) (n + 2);
	memcpy(b + pos + 2, c->GC_data, c->GC_size);
	if (c->GC_size2)
	    memcpy(b + pos + 2 + c->GC_size, c->GC_data2, c->GC_size2);
	*e = (word) (pos + 2);
	pos += RoundUp(n + 2);
    }
    FreeSlot(b, (word) (pos + 2), size - pos);
}

MemHandle LMemCreateResourceBlock(const GocResource *r, GeodeHandle owner,
				  HeapFlags hf, HeapAllocFlags haf)
{
    dword start;
    word size = ResourceBlockSize(r, &start);
    MemHandle mh;

    mh = MemAllocSetOwner(owner, size, (HeapFlags) (hf | HF_LMEM),
			  (HeapAllocFlags) (haf | HAF_ZERO_INIT));
    if (mh)
	FillResourceBlock(mh, r, start, size);
    return mh;
}

/* the discarded block `mh' as resource `r' again (the handle stays);
 * FALSE if there is no memory */
Boolean LMemReloadResourceBlock(MemHandle mh, const GocResource *r)
{
    dword start;
    word size = ResourceBlockSize(r, &start);

    if (!MemReAlloc(mh, size, HAF_ZERO_INIT))
	return FALSE;
    FillResourceBlock(mh, r, start, size);
    return TRUE;
}

/* ---------------------------------------------------------------------
 * LMem blocks in files: the DOS16 layout (VM files, Port32/ABI.md 13b)
 *
 *   LMemBlockHeader   16 bytes: handle, offset, flags, type, blockSize,
 *                     nHandles, freeList, totalFree (words)
 *   rest of a larger  the bytes of the Port32 header after its own
 *   header            LMemBlockHeader, as they are (the headers kept in
 *                     documents have the DOS16 layout: section 14.2)
 *   handle table      at LMBH_offset = Port32 LMBH_offset - 4
 *   heap              the chunks in handle order right after the table,
 *                     each a size word (data size + 2) and its data in a
 *                     slot rounded up to 4; no free chunk
 *
 * The chunk handles of the file are 4 lower than in memory (the Port32
 * header is 20 bytes): chunk handles inside chunk data are not changed.
 * A block may have a gap in its header: gapLen bytes at gapAt in memory
 * that are not in the file (the padding a larger header gets in C, as
 * after HugeArrayDirectory); its chunk handles are 4 + gapLen lower.
 * ------------------------------------------------------------------- */

#define DOS16_LMBH_SIZE	16u
#define LMBH_DELTA	LMEM_DOS16_DELTA
#define ALIGN4(n)	(((n) + 3u) & ~(dword) 3u)

static void Put16(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

static word Get16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

word LMemDOS16Size(MemHandle mh, word gapLen)
{
    const byte *b = MemDeref(mh);
    const LMemBlockHeader *h = LMEM_HDR(b);
    dword size = h->LMBH_offset - LMBH_DELTA - gapLen +
		 2u * h->LMBH_nHandles, i;

    for (i = 0; i < h->LMBH_nHandles; i++) {
	word e = LMEM_WORD(b, h->LMBH_offset + 2 * i);
	if (e && e != LMEM_NOMEM_HANDLE)
	    size += ALIGN4(LMEM_WORD(b, e - 2));
    }
    return size > LMEM_MAX_BLOCK ? 0 : (word) size;
}

/* the header after the LMemBlockHeader: memory to file (toFile) or
 * back, without the gap */
static void CopyHeader(byte *mem, byte *file, word off, word gapAt,
		       word gapLen, Boolean toFile)
{
    word a = gapLen ? (word) (gapAt - sizeof(LMemBlockHeader)) :
		      (word) (off - DOS16_LMBH_SIZE);
    byte *m = mem + sizeof(LMemBlockHeader), *f = file + DOS16_LMBH_SIZE;

    if (toFile) {
	memcpy(f, m, a);
	memcpy(f + a, m + a + gapLen, off - DOS16_LMBH_SIZE - a);
    } else {
	memcpy(m, f, a);
	memcpy(m + a + gapLen, f + a, off - DOS16_LMBH_SIZE - a);
    }
}

word LMemToDOS16(MemHandle mh, byte *out, word gapAt, word gapLen)
{
    byte *b = MemDeref(mh);
    const LMemBlockHeader *h = LMEM_HDR(b);
    word off = (word) (h->LMBH_offset - LMBH_DELTA - gapLen),
	 n = h->LMBH_nHandles;
    dword pos = off + 2u * n, i;

    CopyHeader(b, out, off, gapAt, gapLen, TRUE);
    for (i = 0; i < n; i++) {
	word e = LMEM_WORD(b, h->LMBH_offset + 2 * i), sz;
	if (!e || e == LMEM_NOMEM_HANDLE) {
	    Put16(out + off + 2 * i, e);
	    continue;
	}
	sz = LMEM_WORD(b, e - 2);
	Put16(out + pos, sz);
	memcpy(out + pos + 2, b + e, sz - 2u);
	memset(out + pos + sz, 0, ALIGN4(sz) - sz);
	Put16(out + off + 2 * i, (word) (pos + 2));
	pos += ALIGN4(sz);
    }
    Put16(out, 0);			/* the handle means nothing in a file */
    Put16(out + 2, off);
    Put16(out + 4, h->LMBH_flags);
    Put16(out + 6, (word) h->LMBH_lmemType);
    Put16(out + 8, (word) pos);
    Put16(out + 10, n);
    Put16(out + 12, 0);
    Put16(out + 14, 0);
    return (word) pos;
}

/*
 * LMemIsDOS16VMImage: whether a VM block of a DOS16 file without
 * VMBF_LMEM is an LMem block.  A 16-bit kernel sets the flag only when
 * the block's memory had HF_LMEM, which the asm cleared on the element
 * blocks of transfer items (ttCreate.asm, bodyTransfer.asm,
 * manipUtils.asm, taElement.asm): those of the clipboard, scrapbooks and
 * the documents that keep transfer items.  They still have the header
 * of an LMem block of a VM file: LMF_IS_VM, a handle table, chunks
 * inside LMBH_blockSize, which is the block's size up to the rounding to
 * 16 of the file (all 1050 such blocks of the product's documents, and
 * none of their other blocks, pass; Port32/ABI.md 14.2).
 */
Boolean LMemIsDOS16VMImage(const byte *img, word size)
{
    word off, flags, n, bsize, i;
    dword tableEnd;

    if (size < DOS16_LMBH_SIZE)
	return FALSE;
    off = Get16(img + 2);
    flags = Get16(img + 4);
    n = Get16(img + 10);
    bsize = Get16(img + 8);
    tableEnd = off + 2u * n;
    if (!(flags & LMF_IS_VM) || (flags & LMF_NO_HANDLES) ||
	Get16(img + 6) > LMEM_TYPE_DB_ITEMS || off < DOS16_LMBH_SIZE ||
	(off & 1) || !n || tableEnd > bsize || bsize > size ||
	size - bsize >= 16)
	return FALSE;
    for (i = 0; i < n; i++) {
	word e = Get16(img + off + 2 * i), sz;
	if (!e || e == LMEM_NOMEM_HANDLE)
	    continue;
	if (e < tableEnd + 2 || e > bsize)
	    return FALSE;
	sz = Get16(img + e - 2);
	if (sz < 2 || (dword) e - 2 + sz > bsize)
	    return FALSE;
    }
    return TRUE;
}

MemHandle LMemFromDOS16(const byte *img, word size, Handle owner,
			word gapAt, word gapLen)
{
    word off, n, flags, i;
    dword memOff, start, total, tableEnd;
    MemHandle mh;
    byte *b;
    LMemBlockHeader *h;

    if (size < DOS16_LMBH_SIZE)
	return 0;
    off = Get16(img + 2);
    flags = Get16(img + 4);
    n = Get16(img + 10);
    tableEnd = off + 2u * n;
    if (off < DOS16_LMBH_SIZE || (off & 1) || tableEnd > size ||
	(flags & LMF_NO_HANDLES))
	return 0;
    if (gapLen && off < gapAt - LMBH_DELTA)
	return 0;
    memOff = off + LMBH_DELTA + gapLen;
    start = RoundUp(memOff + 2u * n + 2) - 2;
    total = start + LMEM_ALIGN;		/* a free chunk at the end */
    for (i = 0; i < n; i++) {
	word e = Get16(img + off + 2 * i), sz;
	if (!e || e == LMEM_NOMEM_HANDLE)
	    continue;
	if (e < tableEnd + 2 || e > size)
	    return 0;
	sz = Get16(img + e - 2);
	if (sz < 2 || (dword) e - 2 + sz > size)
	    return 0;
	total += RoundUp(sz);
    }
    if (total > LMEM_MAX_BLOCK)
	return 0;
    mh = MemAllocSetOwner(owner, (word) total, HF_SWAPABLE | HF_LMEM,
			  HAF_ZERO_INIT);
    if (!mh)
	return 0;
    b = MemDeref(mh);
    h = LMEM_HDR(b);
    CopyHeader(b, (byte *) img, off, gapAt, gapLen, FALSE);
    h->LMBH_handle = mh;
    h->LMBH_offset = (word) memOff;
    h->LMBH_flags = flags;
    h->LMBH_lmemType = (LMemType) Get16(img + 6);
    h->LMBH_blockSize = (word) total;
    h->LMBH_nHandles = n;
    h->LMBH_freeList = 0;
    h->LMBH_totalFree = 0;
    start = HeapStart(b);
    for (i = 0; i < n; i++) {
	word e = Get16(img + off + 2 * i), sz;
	if (!e || e == LMEM_NOMEM_HANDLE) {
	    LMEM_WORD(b, memOff + 2 * i) = e;
	    continue;
	}
	sz = Get16(img + e - 2);
	LMEM_WORD(b, start) = sz;
	memcpy(b + start + 2, img + e, sz - 2u);
	LMEM_WORD(b, memOff + 2 * i) = (word) (start + 2);
	start += RoundUp(sz);
    }
    FreeSlot(b, (word) (start + 2), total - start);
    return mh;
}
