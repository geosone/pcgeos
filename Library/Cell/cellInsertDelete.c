/*
 * cellInsertDelete.c -- after cellInsertDelete.asm: RangeInsert moves
 * the cells of a range by RIP_delta, to make room (insert) or to close
 * a gap (delete).  Either the columns move (RIP_delta.P_x) or the rows
 * (RIP_delta.P_y): whole rows, or the cells of a column range of them.
 * The caller has emptied where the cells go.
 *
 * Port32: RIP_cfp is a pointer (CInclude/cell.h), set here as the asm
 * did.
 */
#include "cellInt.h"
#include <string.h>

/* the columns move: the cells right of R_left in rows R_top..R_bottom */
static void InsertColumns(RangeInsertParams *rip)
{
    sword row = rip->RIP_bounds.R_top, last = rip->RIP_bounds.R_bottom;
    sword next = (sword) ComputeNextRowBlockStart((word) row);
    MemHandle mh = 0;
    ChunkHandle ch;
    word off, end;
    Boolean found;
    byte *p;

    while (row <= last) {
	mh = CellLockRowBlock(rip->RIP_cfp, (word) row);
	if (mh) {
	    for (; row <= last && row < next; row++) {
		ch = CellGetRowPointer(mh, (word) row);
		if (!ch)
		    continue;
		end = CellRowSize(mh, ch);
		off = CellFindCellInRow(mh, ch, (byte) rip->RIP_bounds.R_left,
					&found);
		p = CellRowPtr(mh, ch);
		for (; off != end; off += CAE_SIZE)
		    CAE_COLUMN(p + off) += (byte) rip->RIP_delta.P_x;
	    }
	    if (row > last)
		break;
	}
	row = next;
	next = (sword) (next + N_ROWS_PER_ROW_BLOCK);
	CellUnlockAndDirtyRowBlockWithHandle(&mh);
    }
    CellUnlockAndDirtyRowBlockWithHandle(&mh);
}

/* the destination row block locked, made if needed */
static void EnsureDestBlock(InsertRowParams *irp, RangeInsertParams *rip)
{
    if (!irp->IRP_destBlock)
	irp->IRP_destBlock = CellForceLockRowBlock(rip->RIP_cfp,
						   irp->IRP_dest);
}

/* move the cells of R_left..R_right of the source row to the dest row */
static void InsertPartialRowCallback(InsertRowParams *irp,
				     RangeInsertParams *rip, ChunkHandle row)
{
    byte start = (byte) rip->RIP_bounds.R_left;
    byte end = (byte) rip->RIP_bounds.R_right;
    MemHandle smh = irp->IRP_sourceBlock;
    ChunkHandle drow;
    word entries;

    if (!CellComputeRowRangeSize(smh, row, start, end, &entries))
	return;
    EnsureDestBlock(irp, rip);
    drow = CellForceGetRowPointer(irp->IRP_destBlock, irp->IRP_dest);
    CellCopyRowRange(smh, row, irp->IRP_destBlock, drow, start, end);
    if (!CellDeleteRowRange(smh, row, start, end))
	return;
    if (CellZeroRow(rip->RIP_cfp, smh, row, irp->IRP_source))
	irp->IRP_sourceBlock = 0;	/* the source row block is gone */
}

/* move the source row to the dest row */
static void InsertCompleteRowCallback(InsertRowParams *irp,
				      RangeInsertParams *rip,
				      ChunkHandle row)
{
    MemHandle smh = irp->IRP_sourceBlock, dmh;
    byte *sb, *db;
    ChunkHandle dch;
    word size;

    EnsureDestBlock(irp, rip);
    dmh = irp->IRP_destBlock;
    if (dmh == smh) {
	/* the same row block: hand the chunk's data to the dest row */
	sb = MemDeref(smh);
	dch = ComputeRowChunkHandle(sb, irp->IRP_dest);
	*(word *) (sb + dch) = *(word *) (sb + row);
	*(word *) (sb + row) = EMPTY_ROW_CHUNK;
	return;
    }
    size = CellRowSize(smh, row);
    db = MemDeref(dmh);
    dch = ComputeRowChunkHandle(db, irp->IRP_dest);
    LMemReAlloc(ConstructOptr(dmh, dch), size);
    memcpy(CellRowPtr(dmh, dch), CellRowPtr(smh, row), size);
    if (CellZeroRow(rip->RIP_cfp, smh, row, irp->IRP_source))
	irp->IRP_sourceBlock = 0;
}

/*
 * Move the rows R_top..R_bottom by RIP_delta.P_y, the source and the
 * destination row block locked as they go: from the top when they move
 * up, from the bottom when they move down.
 */
static void InsertRowCommon(RangeInsertParams *rip, InsertRowParams *irp)
{
    sword start = rip->RIP_bounds.R_top, end = rip->RIP_bounds.R_bottom;
    sword inc = 1, t;
    ChunkHandle ch;

    if (rip->RIP_delta.P_y >= 0) {
	t = start;
	start = end;
	end = t;
	inc = -1;
    }
    irp->IRP_source = (word) start;
    irp->IRP_end = (word) end;
    irp->IRP_increment = inc;
    irp->IRP_sourceBlock = 0;
    irp->IRP_destBlock = 0;
    irp->IRP_dest = (word) (start + rip->RIP_delta.P_y);
reset:
    CellComputeNextSourceAndDestRBStarts(irp, rip);
    for (;;) {
	if (rip->RIP_delta.P_y >= 0) {
	    if ((sword) irp->IRP_source < (sword) irp->IRP_end)
		break;
	} else if ((sword) irp->IRP_source > (sword) irp->IRP_end)
	    break;
	if (CellEnsureSourceBlock(irp, rip))
	    continue;
	if (irp->IRP_source == irp->IRP_nextSource) {
	    CellUnlockSourceBlock(irp);
	    CellUnlockDestBlock(irp);
	    goto reset;
	}
	ch = CellGetRowPointer(irp->IRP_sourceBlock, irp->IRP_source);
	if (ch)
	    irp->IRP_callback(irp, rip, ch);
	irp->IRP_source += irp->IRP_increment;
	irp->IRP_dest += irp->IRP_increment;
	if (irp->IRP_dest == irp->IRP_nextDest) {
	    CellUnlockDestBlock(irp);
	    goto reset;
	}
    }
    CellUnlockSourceBlock(irp);
    CellUnlockDestBlock(irp);
}

/*
 * Move the cells of RIP_bounds by RIP_delta: the columns right of
 * R_left (P_x != 0), or the rows, whole (all columns) or the cells of
 * R_left..R_right.
 */
void _pascal RangeInsert(CellFunctionParameters *cfp, RangeInsertParams *rip)
{
    InsertRowParams irp;

    rip->RIP_cfp = cfp;
    if (rip->RIP_delta.P_x) {
	InsertColumns(rip);
	return;
    }
    memset(&irp, 0, sizeof(irp));
    if (rip->RIP_bounds.R_left || rip->RIP_bounds.R_right != LARGEST_COLUMN)
	irp.IRP_callback = InsertPartialRowCallback;
    else
	irp.IRP_callback = InsertCompleteRowCallback;
    InsertRowCommon(rip, &irp);
}
