/*
 * cellUtils.c -- after cellUtils.asm: what inserting and deleting rows
 * share: the cells of a column range in a row (size, copy, delete), and
 * the source and destination row blocks of InsertRowCommon.
 */
#include "cellInt.h"
#include <string.h>

/* unlock and dirty the row block *mh if there is one; *mh = 0 */
void CellUnlockAndDirtyRowBlockWithHandle(MemHandle *mh)
{
    if (*mh) {
	VMDirty(*mh);
	VMUnlock(*mh);
    }
    *mh = 0;
}

/*
 * The bytes of the cells of columns start..end in the row; *entries:
 * how many cells.
 */
word CellComputeRowRangeSize(MemHandle mh, ChunkHandle row, byte start,
			     byte end, word *entries)
{
    word size = CellRowSize(mh, row), bytes = 0;
    Boolean found;
    word off = CellFindCellInRow(mh, row, start, &found);
    byte *p = CellRowPtr(mh, row);

    *entries = 0;
    for (; off < size && CAE_COLUMN(p + off) <= end; off += CAE_SIZE) {
	(*entries)++;
	bytes += CAE_SIZE;
    }
    return bytes;
}

/*
 * Copy the cells of columns start..end of the source row into the
 * destination row (which has none of them): their elements, the DB
 * items stay where they are.
 */
void CellCopyRowRange(MemHandle smh, ChunkHandle srow, MemHandle dmh,
		      ChunkHandle drow, byte start, byte end)
{
    word entries, size = CellComputeRowRangeSize(smh, srow, start, end,
						 &entries);
    Boolean found;
    word doff = CellFindCellInRow(dmh, drow, start, &found), soff;

    ((ColumnArrayHeader *) CellRowPtr(dmh, drow))->CAH_numEntries += entries;
    LMemInsertAt(ConstructOptr(dmh, drow), doff, size);
    soff = CellFindCellInRow(smh, srow, start, &found);
    memcpy(CellRowPtr(dmh, drow) + doff, CellRowPtr(smh, srow) + soff, size);
}

/*
 * Delete the cells of columns start..end from the row.  TRUE if they
 * are all of the row: then nothing is deleted, the caller empties the
 * row (ZeroRow).
 */
Boolean CellDeleteRowRange(MemHandle mh, ChunkHandle row, byte start,
			   byte end)
{
    word entries, size = CellComputeRowRangeSize(mh, row, start, end,
						 &entries);
    Boolean found;
    word off;

    if (CellRowSize(mh, row) == size + sizeof(ColumnArrayHeader))
	return TRUE;
    off = CellFindCellInRow(mh, row, start, &found);
    LMemDeleteAt(ConstructOptr(mh, row), off, size);
    ((ColumnArrayHeader *) CellRowPtr(mh, row))->CAH_numEntries -= entries;
    return FALSE;
}

/*
 * The source row block locked.  If there is none, skip to the next
 * source block (the destination along) and return TRUE.
 */
Boolean CellEnsureSourceBlock(InsertRowParams *irp, RangeInsertParams *rip)
{
    word delta;

    if (irp->IRP_sourceBlock)
	return FALSE;
    irp->IRP_sourceBlock = CellLockRowBlock(rip->RIP_cfp, irp->IRP_source);
    if (irp->IRP_sourceBlock)
	return FALSE;
    delta = (word) (irp->IRP_nextSource - irp->IRP_source);
    irp->IRP_dest += delta;
    irp->IRP_source += delta;
    CellUnlockDestBlock(irp);
    CellComputeNextSourceAndDestRBStarts(irp, rip);
    return TRUE;
}

void CellUnlockDestBlock(InsertRowParams *irp)
{
    CellUnlockAndDirtyRowBlockWithHandle(&irp->IRP_destBlock);
}

void CellUnlockSourceBlock(InsertRowParams *irp)
{
    CellUnlockAndDirtyRowBlockWithHandle(&irp->IRP_sourceBlock);
}

/*
 * The rows where the source and the destination enter their next row
 * block: the first row of the next block when the rows move up (delta
 * < 0, going down the rows), the last row of the previous block when
 * they move down.
 */
void CellComputeNextSourceAndDestRBStarts(InsertRowParams *irp,
					  RangeInsertParams *rip)
{
    word up = 1, sub = 0;

    if (rip->RIP_delta.P_y >= 0) {
	up = 0;
	sub = 1;
    }
    irp->IRP_nextSource = (word) ((((irp->IRP_source >>
				     ROW_TO_ROW_BLOCK_SHIFT_COUNT) + up) <<
				   ROW_TO_ROW_BLOCK_SHIFT_COUNT) - sub);
    irp->IRP_nextDest = (word) ((((irp->IRP_dest >>
				   ROW_TO_ROW_BLOCK_SHIFT_COUNT) + up) <<
				 ROW_TO_ROW_BLOCK_SHIFT_COUNT) - sub);
}
