/*
 * lmemErrorCheck.c -- after lmemErrorCheck.asm: ECCheckLMemHandle,
 * ECCheckLMemHandleNS, ECLMemValidateHeap (ECLMemValidateHeapFar of the
 * asm, exported as ECLMemValidateHeap) and the heap checks behind it:
 * LMValidateHeap, LMValidateSizes, LMValidateFreeList,
 * LMValidateHandleTable, LMValidateHandle, LMValidateChunks,
 * LMValidateChunk, LMValidateFlags.
 *
 * The checks follow the asm, against the Port32 layout of an LMem block
 * (lmemCode.c):
 *
 *   - The heap starts where the first chunk's data is LMEM_ALIGN (8)
 *     aligned (HeapStart of lmemCode.c), not right after the handle
 *     table: there may be up to 6 bytes of padding in between.  Chunk
 *     data is aligned to 8, not only to a word.
 *   - A used chunk's size word is its data size + 2 as in the asm; its
 *     slot is that rounded up to 8 (the asm: 4).  A free chunk's size
 *     word is its whole slot, a non-zero multiple of 8.
 *   - Port32 does not fill free chunks and the slack at the end of used
 *     chunks with 0xcc (ECInitFreeChunk, ECInitEndOfChunk have no
 *     counterpart), so the ECF_FREE checks of those bytes in
 *     LMValidateChunk are left out; ECF_FREE still checks the free
 *     list.
 *   - LMEM_BAD_EC_FLAGS cannot happen (every bit of the word is an
 *     ErrorCheckingFlags bit in the C header) and is not checked.
 *   - LMValidateSizes compares the block size with the handle's size,
 *     both rounded up to a paragraph as in the asm.
 *   - LMValidateFlags: ECCheckOD of the block's output (only with
 *     ECF_HIGH, as the asm) checks the handle's type only: a thread with
 *     an event queue, a queue or a memory handle (the asm locked the
 *     block of an object run by the current thread to check the object;
 *     objectErrorCheck.asm has no C counterpart yet).  ECCheckClass of
 *     an object's class (only with ECF_NORMAL, as CheckClass) is done
 *     here (LMCheckClass) with the limits of the asm.  The flags of
 *     handles beyond the size of the flags chunk are not read.
 *
 * Also here, beside them, from objectErrorCheck.asm and
 * lmemErrorCheck.asm: ECCheckClass, ECLMemValidateHandle and
 * ECCheckLMemObject (CheckLMemObject: an object in a locked object
 * block, ECF_NORMAL for the chunk handle, ECF_HIGH for the rest).  The
 * asm checked that ds:[0] named the block and then that the block was
 * no process; given an optr, Port32 checks the handle (a memory handle,
 * no core block, HF_LMEM) before it reads the block's header.
 * ECCheckObject (CheckObject: with ECF_HIGH, an object of an LMem block
 * is checked as ECCheckLMemObject; a process passes) and ECCheckLMemOD
 * (a null optr passes; no process; an object of a block run by this
 * thread is checked with the block locked, else the handle only).
 *
 * Without ERROR_CHECK they do nothing, as the asm.
 */
#include "kernelC.h"
#include "lmemMacros.h"
#include "ghal.h"

#include <ec.h>
#include <object.h>

void ECCheckLMemHandle(MemHandle mh)	    { ECCheckHandleType(mh, HT_MEM, FALSE); }
void ECCheckLMemHandleNS(MemHandle mh)	    { ECCheckHandleType(mh, HT_MEM, FALSE); }

#if ERROR_CHECK

/* what LMValidateChunk checks for (ChunkTypes) */
typedef enum {
    LM_FREE_CHUNK,
    LM_USED_CHUNK,
    LM_UNKNOWN_CHUNK
} ChunkTypes;

/* the offset of the first chunk's size word (HeapStart of lmemCode.c) */
static dword LMHeapStart(const byte *b)
{
    dword tableEnd = LMEM_HDR(b)->LMBH_offset +
		     2u * LMEM_HDR(b)->LMBH_nHandles;
    return RoundUp(tableEnd + 2) - 2;
}

#define PARA_ROUND(n)	(((dword) (n) + 15u) & ~(dword) 15u)

/* LMValidateSizes: the block size matches the handle's, and the chunks
 * fill the heap exactly */
static void LMValidateSizes(const byte *b)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    dword pos, end = h->LMBH_blockSize, left;

    if (PARA_ROUND(h->LMBH_blockSize) !=
	PARA_ROUND(MemGetInfo(h->LMBH_handle, MGIT_SIZE)))
	KernelFatal(LMEM_INVALID_BLOCK_SIZE);
    if (h->LMBH_flags & LMF_NO_HANDLES)
	return;
    pos = LMHeapStart(b);
    if (pos > end)
	KernelFatal(LMEM_HEAP_SIZES_DONT_ADD_UP);
    left = end - pos;				/* sum of the slots */
    while (pos < end) {
	dword slot = RoundUp((dword) LMEM_WORD(b, pos));
	if (slot < LMEM_ALIGN)
	    KernelFatal(LMEM_CHUNK_SIZE_LESS_THAN_FOUR);
	if (slot > left)
	    KernelFatal(LMEM_HEAP_SIZES_DONT_ADD_UP);
	left -= slot;
	pos += slot;
    }
    if (left != 0)
	KernelFatal(LMEM_HEAP_SIZES_DONT_ADD_UP);
}

/* LMValidateChunk: the chunk with its data at `data' */
static void LMValidateChunk(const byte *b, word data, ChunkTypes type)
{
    const LMemBlockHeader *h = LMEM_HDR(b);

    if (data < LMHeapStart(b) + 2)
	KernelFatal(LMEM_ADDR_BEFORE_HEAP_START);
    if (data >= h->LMBH_blockSize)
	KernelFatal(LMEM_ADDR_AFTER_HEAP_END);
    if (data % LMEM_ALIGN)			/* the asm: odd */
	KernelFatal(LMEM_ADDR_NOT_WORD_ALIGNED);
    if (type == LM_FREE_CHUNK) {
	dword slot = LMEM_WORD(b, data - 2);
	if (slot == 0 || slot % LMEM_ALIGN)
	    KernelFatal(LMEM_FREE_CHUNK_SIZE_NOT_MULTIPLE_OF_FOUR);
	if (data - 2u + slot > h->LMBH_blockSize)
	    KernelFatal(LMEM_ADDR_AFTER_HEAP_END);
    }
    /* the asm checked the 0xcc bytes of free chunks and at the end of
     * used ones here (ECF_FREE): Port32 does not write them */
}

/* LMValidateFreeList: sorted, inside the heap, and adding up to
 * LMBH_totalFree */
static void LMValidateFreeList(const byte *b)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    dword left = h->LMBH_totalFree;
    word f, prev = 0;

    for (f = h->LMBH_freeList; f; f = LMEM_WORD(b, f)) {
	dword slot;
	if (left > h->LMBH_blockSize)
	    KernelFatal(LMEM_FREE_SPACE_EXCEEDS_BLOCK_SIZE);
	if (prev >= f)
	    KernelFatal(LMEM_FREE_LIST_NOT_SORTED);
	prev = f;
	LMValidateChunk(b, f, LM_FREE_CHUNK);
	slot = LMEM_WORD(b, f - 2);
	if (slot > left)
	    KernelFatal(LMEM_SUM_OF_FREE_CHUNKS_EXCEEDS_LMBH_totalFree);
	left -= slot;
    }
    if (left != 0)
	KernelFatal(LMEM_FREE_SPACE_DOESNT_ADD_UP);
}

/* LMValidateHandle: the handle at `ch' (an offset in the block) */
static void LMValidateHandle(const byte *b, word ch)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    word v;

    if (ch & 1)
	KernelFatal(LMEM_CHUNK_HANDLE_AT_ODD_ADDRESS);
    if (h->LMBH_nHandles == 0)
	KernelFatal(LMEM_HANDLE_BEYOND_HANDLE_TABLE);
    if (ch < h->LMBH_offset)
	KernelFatal(LMEM_HANDLE_BEFORE_HANDLE_TABLE);
    if ((dword) (ch - h->LMBH_offset) >= 2u * h->LMBH_nHandles)
	KernelFatal(LMEM_HANDLE_BEYOND_HANDLE_TABLE);
    v = LMEM_WORD(b, ch);
    if (v == 0 || v == LMEM_NOMEM_HANDLE)
	return;
    LMValidateChunk(b, v, LM_USED_CHUNK);
}

/* LMValidateHandleTable: every handle, and no two at the same chunk */
static void LMValidateHandleTable(const byte *b)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    const word *table = &LMEM_WORD(b, h->LMBH_offset);
    word n = h->LMBH_nHandles, i, j;

    if (h->LMBH_flags & LMF_NO_HANDLES)
	return;
    for (i = 0; i < n; i++) {
	LMValidateHandle(b, (word) (h->LMBH_offset + 2 * i));
	if (table[i] == 0 || table[i] == LMEM_NOMEM_HANDLE)
	    continue;
	for (j = (word) (i + 1); j < n; j++)
	    if (table[j] == table[i])
		KernelFatal(LMEM_TWO_HANDLES_WITH_THE_SAME_ADDRESS);
    }
}

/* LMValidateChunks: every chunk of the heap, in address order */
static void LMValidateChunks(const byte *b)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    dword pos, end = h->LMBH_blockSize;

    if (h->LMBH_flags & LMF_NO_HANDLES)
	return;
    for (pos = LMHeapStart(b) + 2; pos < end;) {
	dword slot;
	LMValidateChunk(b, (word) pos, LM_UNKNOWN_CHUNK);
	slot = RoundUp((dword) LMEM_WORD(b, pos - 2));
	if (slot == 0)			/* LMValidateSizes saw it unless
					 * ECF_LMEM was off: never loop */
	    KernelFatal(LMEM_CHUNK_SIZE_LESS_THAN_FOUR);
	pos += slot;
    }
}

/* CheckClass of objectErrorCheck.asm (ECCheckClass) */
static void LMCheckClass(const ClassStruct *cls)
{
    if (!(SysGetECLevel(NULL) & ECF_NORMAL))
	return;
    if (cls == NULL ||
	(cls->Class_flags & 0x01) ||		/* not a ClassFlags bit */
	cls->Class_methodCount > 4096 ||
	cls->Class_masterOffset > 256 ||
	(cls->Class_masterOffset & 1) ||
	cls->Class_instanceSize > 16384)
	KernelFatal(BAD_CLASS);
}

/* ECCheckOD of objectErrorCheck.asm, as far as Port32 has it: the
 * handle's type */
static void LMCheckOD(optr od)
{
    Handle hd = OptrToHandle(od);
    HandleEntry *he;

    if (hd == 0 || !(SysGetECLevel(NULL) & ECF_HIGH))
	return;
    he = HandleEntryPeek(hd);
    if (he && he->HE_type == SIG_THREAD && he->HE_addr &&
	((KThread *) he->HE_addr)->T_eventQueue)
	return;				/* a thread with a queue */
    if (he && he->HE_type == SIG_QUEUE)
	return;
    ECCheckHandleType(hd, HT_MEM, FALSE);	/* process or object block */
}

/* ECCheckOD for the geodes (ec.h): the same check, the handle's type */
void ECCheckOD(optr od)
{
    LMCheckOD(od);
}

/* LMValidateFlags: the output of an object block, and the flags chunk
 * (if any) of a relocated block: only ObjChunkFlags bits, and a valid
 * class for each object */
static void LMValidateFlags(const byte *b)
{
    const LMemBlockHeader *h = LMEM_HDR(b);
    const word *table;
    word flagsData, flagsSize, n, i;

    if ((h->LMBH_flags & LMF_RELOCATED) &&
	h->LMBH_lmemType == LMEM_TYPE_OBJ_BLOCK) {
	optr out = ((const ObjLMemBlockHeader *) b)->OLMBH_output;
	/* the block itself: checked below (no endless recursion) */
	if (OptrToHandle(out) != h->LMBH_handle)
	    LMCheckOD(out);
    }
    if (!(h->LMBH_flags & LMF_HAS_FLAGS) || !(h->LMBH_flags & LMF_RELOCATED))
	return;
    if (h->LMBH_nHandles == 0)
	return;
    table = &LMEM_WORD(b, h->LMBH_offset);
    flagsData = table[0];
    if (flagsData == 0 || flagsData == LMEM_NOMEM_HANDLE)
	return;
    flagsSize = (word) (LMEM_WORD(b, flagsData - 2) - 2);
    n = h->LMBH_nHandles < flagsSize ? h->LMBH_nHandles : flagsSize;
    for (i = 1; i < n; i++) {		/* not the flags chunk itself */
	ObjChunkFlags f = b[flagsData + i];
	word v = table[i];
	if (v == 0 || v == LMEM_NOMEM_HANDLE)
	    continue;
	if (f & ~(OCF_VARDATA_RELOC | OCF_DIRTY | OCF_IGNORE_DIRTY |
		  OCF_IN_RESOURCE | OCF_IS_OBJECT))
	    KernelFatal(LMEM_BAD_FLAGS);
	if (f & OCF_IS_OBJECT) {
	    if (LMEM_WORD(b, v - 2) - 2u < sizeof(ClassStruct *))
		KernelFatal(BAD_CLASS);
	    LMCheckClass(*(ClassStruct * const *) (b + v));
	}
    }
}

/* LMValidateHeap: as the EC level asks */
static void LMValidateHeap(const byte *b)
{
    ErrorCheckingFlags ec = SysGetECLevel(NULL);

    if (ec & ECF_LMEM)
	LMValidateSizes(b);
    if (ec & ECF_FREE)
	LMValidateFreeList(b);
    if (ec & ECF_LMEM)
	LMValidateHandleTable(b);
    if (ec & ECF_LMEM)
	LMValidateChunks(b);
    if (ec & ECF_LMEM)
	LMValidateFlags(b);
}

#endif /* ERROR_CHECK */

/* ECLMemValidateHeapFar (ECLMemValidateHeap): the whole heap of `mh',
 * unless LMemAlloc and friends are inside it (LMF_IN_LMEM_ALLOC) or
 * neither ECF_LMEM nor ECF_FREE is on */
void ECLMemValidateHeap(MemHandle mh)
{
#if ERROR_CHECK
    const byte *b;

    /* the level first: with the checks off the block is not touched */
    if (!(SysGetECLevel(NULL) & (ECF_LMEM | ECF_FREE)))
	return;
    b = LMemBlockOf(mh);
    if (LMEM_HDR(b)->LMBH_flags & LMF_IN_LMEM_ALLOC)
	return;
    if (LMEM_HDR(b)->LMBH_handle != mh)
	KernelFatal(CORRUPTED_LMEM_BLOCK);
    LMValidateHeap(b);
#else
    (void) mh;
#endif
}

/* ECCheckClass (objectErrorCheck.asm): CheckClass, the class pointer
 * sane (as LMCheckClass for the class of an object) */
void ECCheckClass(ClassStruct *class)
{
#if ERROR_CHECK
    LMCheckClass(class);
#else
    (void) class;
#endif
}

/* ECLMemValidateHandle (lmemErrorCheck.asm): with ECF_HIGH, the chunk
 * handle of `o' lies in the handle table, and a used chunk in the heap */
void ECLMemValidateHandle(optr o)
{
#if ERROR_CHECK
    if (!(SysGetECLevel(NULL) & ECF_HIGH))
	return;
    LMValidateHandle(LMemBlockOf(OptrToHandle(o)), OptrToChunk(o));
#else
    (void) o;
#endif
}

/* ECLMemExists (lmemCode.asm): the heap valid, the handle valid and the
 * chunk there: a handle whose chunk pointer is 0 is ILLEGAL_HANDLE */
void ECLMemExists(optr o)
{
#if ERROR_CHECK
    MemHandle mh = OptrToHandle(o);
    const byte *b;
    word ch = OptrToChunk(o);

    ECLMemValidateHeap(mh);
    ECLMemValidateHandle(o);
    if (!(SysGetECLevel(NULL) & ECF_NORMAL))
	return;
    b = LMemBlockOf(mh);
    if (ch & 1 || ch < LMEM_HDR(b)->LMBH_offset ||
	(dword) (ch - LMEM_HDR(b)->LMBH_offset) >= 2u * LMEM_HDR(b)->LMBH_nHandles ||
	LMEM_WORD(b, ch) == 0)
	KernelFatal(ILLEGAL_HANDLE);
#else
    (void) o;
#endif
}

/* ECCheckLMemObject (CheckLMemObject of objectErrorCheck.asm): `obj' is
 * an object of a locked object block, not a process; with ECF_HIGH the
 * whole heap is validated too */
void ECCheckLMemObject(optr obj)
{
#if ERROR_CHECK
    ErrorCheckingFlags ec = SysGetECLevel(NULL);
    MemHandle mh = OptrToHandle(obj);
    ChunkHandle ch = OptrToChunk(obj);
    const HandleEntry *he;
    const byte *b;
    word v;

    if (!(ec & ECF_NORMAL))			/* CheckNormalECEnabled */
	return;
    if (ch & 1)
	KernelFatal(LMEM_CHUNK_HANDLE_AT_ODD_ADDRESS);
    if (!(ec & ECF_HIGH))
	return;
    ECCheckHandleType(mh, HT_MEM, FALSE);	/* CheckNotProcess */
    he = HandleEntryOf(mh);
    if (he->HE_owner == mh)
	KernelFatal(PROCESS_HANDLE_NOT_ALLOWED);
    if (!(he->HE_flags & HF_LMEM))
	KernelFatal(OBJECT_NOT_IN_LMEM_BLOCK);
    b = he->HE_addr;				/* CheckSelfReferencedMemSeg */
    if (!b || LMEM_HDR(b)->LMBH_handle != mh)
	KernelFatal(HANDLE_OF_BLOCK_NOT_STORED_IN_DS_0);
    if (LMEM_HDR(b)->LMBH_lmemType != LMEM_TYPE_OBJ_BLOCK)
	KernelFatal(OBJECT_NOT_IN_OBJECT_BLOCK);
    LMValidateHandle(b, ch);			/* ECLMemValidateHandle */
    v = LMEM_WORD(b, ch);
    if (v == LMEM_NOMEM_HANDLE)
	KernelFatal(OBJECT_CHUNK_EMPTY);
    if (v == 0)
	KernelFatal(OBJECT_CHUNK_HANDLE_FREE);
    if (LMEM_WORD(b, v - 2) - 2u < sizeof(ClassStruct *))
	KernelFatal(BAD_CLASS);			/* no room for the class */
    LMCheckClass(*(ClassStruct * const *) (b + v));
    ECLMemValidateHeap(mh);
#else
    (void) obj;
#endif
}

/* ECCheckObject (CheckObject of objectErrorCheck.asm): `obj' is an
 * object; with ECF_HIGH one in an LMem block is checked as
 * ECCheckLMemObject (the asm let a process through: its dgroup is no
 * LMem block; here its core block or thread handle) */
void ECCheckObject(optr obj)
{
#if ERROR_CHECK
    MemHandle mh = OptrToHandle(obj);
    const HandleEntry *he;

    if (!(SysGetECLevel(NULL) & ECF_HIGH))
	return;
    he = HandleEntryOf(mh);
    if (he->HE_type != HT_MEM || he->HE_owner == mh ||
	!(he->HE_flags & HF_LMEM))
	return;
    ECCheckLMemObject(obj);
#else
    (void) obj;
#endif
}

/* ECCheckLMemOD (objectErrorCheck.asm): `o' is null or an object of an
 * LMem block, no process.  Run by another thread the block may not be
 * locked here: then only the handle is checked. */
void ECCheckLMemOD(optr o)
{
#if ERROR_CHECK
    MemHandle mh = OptrToHandle(o);

    if (!(SysGetECLevel(NULL) & ECF_NORMAL))	/* CheckNormalECEnabled */
	return;
    if (mh == NullHandle)
	return;
    ECCheckHandleType(mh, HT_MEM, FALSE);	/* CheckNotProcess */
    if (HandleEntryOf(mh)->HE_owner == mh)
	KernelFatal(PROCESS_HANDLE_NOT_ALLOWED);
    if (ObjTestIfObjBlockRunByCurThread(mh)) {
	(void) ObjLockObjBlock(mh);
	ECCheckLMemObject(o);
	MemUnlock(mh);
    }
    ECCheckLMemHandleNS(mh);
#else
    (void) o;
#endif
}
