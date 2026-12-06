/*
 * cellRow.c -- after cellRow.asm: the row blocks and the rows in them.
 *
 * A row block is an LMem VM block (ROW_BLOCK_ID) of N_ROWS_PER_ROW_BLOCK
 * chunks, one per row; an empty row is a chunk without data
 * (LMEM_NOMEM_HANDLE, the asm's -1).  A row block whose rows are all
 * empty is freed.  CFP_rowBlocks holds the VM block of each row block
 * (0: none).
 */
#include "cellInt.h"
#include <string.h>

/* the row block of `row', locked, or 0 if there is none */
MemHandle CellLockRowBlock(CellFunctionParameters *cfp, word row)
{
    VMBlockHandle vmb = cfp->CFP_rowBlocks[ComputeRowBlockIndex(row)];
    MemHandle mh;
    LMemBlockHeader *h;

    if (!vmb)
	return 0;
    CellECCheckCellParams(cfp);
    h = VMLock(cfp->CFP_file, vmb, &mh);
    h->LMBH_handle = mh;
    return mh;
}

/* the row block of `row', locked, made if there is none */
MemHandle CellForceLockRowBlock(CellFunctionParameters *cfp, word row)
{
    MemHandle mh = CellLockRowBlock(cfp, row);

    if (mh)
	return mh;
    CellCreateRowBlock(cfp, row);
    return CellLockRowBlock(cfp, row);
}

/* the data of row chunk `row' */
byte *CellRowPtr(MemHandle mh, ChunkHandle row)
{
    return LMemDeref(ConstructOptr(mh, row));
}

/* the size of row chunk `row' (0: an empty row) */
word CellRowSize(MemHandle mh, ChunkHandle row)
{
    return LMemGetChunkSize(ConstructOptr(mh, row));
}

/* the chunk of `row' if the row has data, else 0 */
ChunkHandle CellGetRowPointer(MemHandle mh, word row)
{
    ChunkHandle ch = ComputeRowChunkHandle(MemDeref(mh), row);

    if (!CellRowSize(mh, ch))
	return 0;
    CellECCheckRowOrder(mh, ch);
    return ch;
}

/* the chunk of `row', made an empty row (no cells) if it had no data */
ChunkHandle CellForceGetRowPointer(MemHandle mh, word row)
{
    ChunkHandle ch = CellGetRowPointer(mh, row);

    return ch ? ch : CellCreateEmptyRow(mh, row);
}

/*
 * The offset in the row of the cell in `column', or where it would go
 * (the first cell of a larger column, or the end); *found tells which.
 */
word CellFindCellInRow(MemHandle mh, ChunkHandle row, byte column,
		       Boolean *found)
{
    byte *p = CellRowPtr(mh, row);
    word n = ((ColumnArrayHeader *) p)->CAH_numEntries;
    word off = sizeof(ColumnArrayHeader);

    *found = FALSE;
    for (; n; n--, off += CAE_SIZE) {
	if (column == CAE_COLUMN(p + off)) {
	    *found = TRUE;
	    break;
	}
	if (column < CAE_COLUMN(p + off))
	    break;
    }
    return off;
}

/*
 * The offset of the cell in `column', made (with a new DB item of
 * DEFAULT_CELL_SIZE, ungrouped) if it was not there.
 */
word CellForceFindCellInRow(MemHandle mh, ChunkHandle row, byte column,
			    VMFileHandle file)
{
    Boolean found;
    word off = CellFindCellInRow(mh, row, column, &found);
    DBGroupAndItem gi;
    byte *p;

    if (found)
	return off;
    LMemInsertAt(ConstructOptr(mh, row), off, CAE_SIZE);
    ((ColumnArrayHeader *) CellRowPtr(mh, row))->CAH_numEntries++;
    gi = DBAllocUngrouped(file, DEFAULT_CELL_SIZE);
    p = CellRowPtr(mh, row) + off;
    CAE_COLUMN(p) = column;
    CAE_SET_GROUP(p, DBGroupFromGroupAndItem(gi));
    CAE_SET_ITEM(p, DBItemFromGroupAndItem(gi));
    VMDirty(mh);
    return off;
}

/* take the cell out of its row (it must be there), the row and its row
 * block too if they become empty */
void CellRowDeleteCell(CellFunctionParameters *cfp, word row, byte column)
{
    MemHandle mh = CellLockRowBlock(cfp, row);
    ChunkHandle ch;
    word off;
    Boolean found;
    ColumnArrayHeader *cah;

    EC_ERROR_IF(!mh, ROW_BLOCK_MUST_EXIST);
    ch = CellGetRowPointer(mh, row);
    EC_ERROR_IF(!ch, ROW_MUST_EXIST);
    off = CellFindCellInRow(mh, ch, column, &found);
    EC_ERROR_IF(!found, CELL_MUST_EXIST);
    cah = (ColumnArrayHeader *) CellRowPtr(mh, ch);
    if (--cah->CAH_numEntries == 0) {
	if (CellZeroRow(cfp, mh, ch, row))
	    return;			/* the row block is gone */
    } else
	LMemDeleteAt(ConstructOptr(mh, ch), off, CAE_SIZE);
    CellUnlockAndDirtyRowBlock(mh);
}

/*
 * Make row `row' (chunk `ch' of locked row block `mh') empty.  If all
 * rows of the block are empty, the block is freed (unlocked once):
 * TRUE.
 */
Boolean CellZeroRow(CellFunctionParameters *cfp, MemHandle mh,
		    ChunkHandle ch, word row)
{
    byte *b;
    LMemBlockHeader *h;
    word i;

    LMemReAlloc(ConstructOptr(mh, ch), 0);
    b = MemDeref(mh);
    h = (LMemBlockHeader *) b;
    for (i = 0; i < N_ROWS_PER_ROW_BLOCK; i++)
	if (*(word *) (b + h->LMBH_offset + 2 * i) != EMPTY_ROW_CHUNK)
	    return FALSE;
    CellFreeRowBlock(cfp, mh, row);
    return TRUE;
}

/* a new row block for `row', with all its rows empty */
void CellCreateRowBlock(CellFunctionParameters *cfp, word row)
{
    word index = ComputeRowBlockIndex(row);
    VMBlockHandle vmb;
    MemHandle mh;
    byte *b;
    LMemBlockHeader *h;
    word i;

    CellECCheckCellParams(cfp);
    vmb = VMAlloc(cfp->CFP_file,
		  sizeof(LMemBlockHeader) + 2 * N_ROWS_PER_ROW_BLOCK,
		  ROW_BLOCK_ID);
    cfp->CFP_rowBlocks[index] = vmb;
    cfp->CFP_flags |= CFPF_DIRTY;
    (void) VMLock(cfp->CFP_file, vmb, &mh);
    LMemInitHeap(mh, LMEM_TYPE_GENERAL, 0, sizeof(LMemBlockHeader),
		 N_ROWS_PER_ROW_BLOCK, INITIAL_ROW_BLOCK_FREE_SPACE);
    b = MemDeref(mh);
    h = (LMemBlockHeader *) b;
    h->LMBH_flags |= LMF_IS_VM;
    for (i = 0; i < N_ROWS_PER_ROW_BLOCK; i++)
	*(word *) (b + h->LMBH_offset + 2 * i) = EMPTY_ROW_CHUNK;
    CellUnlockAndDirtyRowBlock(mh);
}

/* row `row' of the locked row block, made a row without cells */
ChunkHandle CellCreateEmptyRow(MemHandle mh, word row)
{
    ChunkHandle ch = ComputeRowChunkHandle(MemDeref(mh), row);

    LMemReAlloc(ConstructOptr(mh, ch), sizeof(ColumnArrayHeader));
    memset(CellRowPtr(mh, ch), 0, sizeof(ColumnArrayHeader));
    VMDirty(mh);
    return ch;
}

/* unlock (once) and free the row block of `row' */
void CellFreeRowBlock(CellFunctionParameters *cfp, MemHandle mh, word row)
{
    word index = ComputeRowBlockIndex(row);

    VMUnlock(mh);
    CellECCheckCellParams(cfp);
    VMFree(cfp->CFP_file, cfp->CFP_rowBlocks[index]);
    cfp->CFP_rowBlocks[index] = 0;
    cfp->CFP_flags |= CFPF_DIRTY;
}

void CellUnlockAndDirtyRowBlock(MemHandle mh)
{
    VMDirty(mh);
    VMUnlock(mh);
}

void CellUnlockRowBlock(MemHandle mh)
{
    VMUnlock(mh);
}
