/*
 * cellRange.c -- after cellRange.asm: RangeExists and RangeEnum, which
 * calls back for the cells of a range: those with data (row block by
 * row block, row by row), all of them, or those of rows whose flags
 * match (cellFlags.c).
 *
 * Port32: one RangeEnum with the C interface (the asm's RangeEnum and
 * its C stub RANGEENUM).  The callback is REP_callback of the
 * CRangeEnumParams, called with RangeEnumCallbackParams and returning
 * RANGE_ENUM_CALLBACK_RETURN_VALUE(halt, flags), as the 16-bit C
 * callbacks.  RECP_cellData is the locked cell (NULL if the cell does
 * not exist or REF_NO_LOCK).  The asm's callbacks also returned the
 * cell's segment, which can change when they make the cell
 * (REF_CELL_ALLOCATED); here they store the cell in REP_cellData (see
 * CInclude/cell.h).
 *
 * A callback may free cells and so rows and row blocks
 * (REF_CELL_FREED, REF_OTHER_ALLOC_OR_FREE): then the row is looked up
 * again (ResynchRow).  A row block freed by the callback is gone even
 * though RangeEnum had it locked (VMFree frees a locked block); it is
 * never touched again.  (The asm unlocked such a block once more when
 * the callback aborted too.)
 */
#include "cellInt.h"
#include <string.h>

/* RangeExists' callback: a cell exists */
static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
ExistsCallback(RangeEnumCallbackParams p)
{
    *(Boolean *) p.RECP_params->REP_locals = TRUE;
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(TRUE, p.RECP_rangeFlags);
}

/* TRUE if a cell of the range has data */
Boolean _pascal RangeExists(CellFunctionParameters *cfp,
			    word rowStart, word colStart,
			    word rowEnd, word colEnd)
{
    CRangeEnumParams crep;
    Boolean found = FALSE;

    memset(&crep, 0, sizeof(crep));
    crep.CREP_params.REP_bounds.R_top = rowStart;
    crep.CREP_params.REP_bounds.R_bottom = rowEnd;
    crep.CREP_params.REP_bounds.R_left = (byte) colStart;
    crep.CREP_params.REP_bounds.R_right = (byte) colEnd;
    crep.CREP_params.REP_callback = ExistsCallback;
    crep.CREP_params.REP_locals = &found;
    (void) RangeEnum(cfp, &crep, 0);
    return found;
}

/*
 * Call the callback for a cell (`*cell' locked, or NULL).  Returns the
 * flags as the callback left them; *abort if it asked to stop.  The
 * callback may store the cell in REP_cellData (it made it).
 */
RangeEnumFlags CellRangeEnumCall(RangeEnumParams *rep, word row,
				 word column, void **cell, Boolean *abort,
				 RangeEnumFlags flags)
{
    RangeEnumCallbackParams p;
    dword r;

    p.RECP_params = rep;
    p.RECP_row = row;
    p.RECP_column = column;
    p.RECP_cellData = *cell;
    p.RECP_rangeFlags = flags;
    rep->REP_cellData = *cell;
    r = rep->REP_callback(p);
    *cell = rep->REP_cellData;
    *abort = (byte) (r >> 24) != 0;
    return (RangeEnumFlags) (r >> 16);
}

/*
 * Before the callback: the row flags (REF_ROW_FLAGS), and the cell
 * locked unless REF_NO_LOCK.  TRUE if the cell exists.
 */
Boolean CellRangeEnumLockCell(CellFunctionParameters *cfp,
			      RangeEnumParams *rep, word row, word column,
			      RangeEnumFlags flags, void **cell)
{
    DBGroup group;
    DBItem item;

    *cell = NULL;
    if (flags & REF_ROW_FLAGS) {
	rep->REP_flagRow = row;
	rep->REP_rowFlags = (word) RowGetFlags(cfp, row);
    }
    if (!CellCheckCellDBItem(cfp, row, (byte) column, &group, &item))
	return FALSE;
    if (!(flags & REF_NO_LOCK)) {
	CellECCheckCellParams(cfp);
	*cell = DBLock(cfp->CFP_file, group, item);
    }
    return TRUE;
}

/*
 * After the callback: the row flags it changed (REF_ROW_FLAGS_MODIFIED)
 * stored, and the cell unlocked if it is locked: it existed or the
 * callback made it, and the callback did not free it.
 */
void CellRangeEnumUnlockCell(RangeEnumParams *rep, RangeEnumFlags flags,
			     Boolean exists, void *cell)
{
    if (flags & REF_ROW_FLAGS_MODIFIED) {
	EC_ERROR_IF(!(flags & REF_ROW_FLAGS),
		    MUST_PASS_REF_ROW_FLAGS_TO_RETURN_REF_ROW_FLAGS_MODIFIED);
	(void) RowSetFlags(rep->REP_cfp, rep->REP_flagRow, rep->REP_rowFlags);
    }
    if (flags & (REF_NO_LOCK | REF_CELL_FREED))
	return;
    if ((flags & REF_CELL_ALLOCATED) || exists)
	DBUnlock(cell);
}

/* REF_ALL_CELLS: every cell of the range */
static Boolean RangeEnumAllCells(CellFunctionParameters *cfp,
				 RangeEnumParams *rep, RangeEnumFlags flags)
{
    word row, column;
    void *cell;
    Boolean exists, abort;
    RangeEnumFlags f;

    for (row = rep->REP_bounds.R_top;
	 row <= (word) rep->REP_bounds.R_bottom; row++)
	for (column = rep->REP_bounds.R_left;
	     column <= (word) rep->REP_bounds.R_right; column++) {
	    CellECCheckRange(&rep->REP_bounds);
	    exists = CellRangeEnumLockCell(cfp, rep, row, column, flags,
					   &cell);
	    f = CellRangeEnumCall(rep, row, column, &cell, &abort, flags);
	    CellRangeEnumUnlockCell(rep, f, exists, cell);
	    if (abort)
		return TRUE;
	}
    return FALSE;
}

/*
 * The row block of `row' after a callback that freed or made cells:
 * locked still (the one RangeEnum locked), or gone.
 */
static Boolean RowBlockStillHere(RangeEnumParams *rep, word row,
				 MemHandle mh)
{
    CellFunctionParameters *cfp = rep->REP_cfp;
    VMBlockHandle vmb = cfp->CFP_rowBlocks[ComputeRowBlockIndex(row)];

    return vmb && VMVMBlockToMemBlock(cfp->CFP_file, vmb) == mh;
}

/*
 * ResynchRow: where to go on in the row after the cell in `column'
 * (-1: before the first): the offset of the first cell of a larger
 * column.  Returns FALSE if the row block is gone; the row itself may be
 * gone (its chunk without data), which the caller checks.
 */
static Boolean ResynchRow(RangeEnumParams *rep, word row, MemHandle mh,
			  ChunkHandle ch, word column, word *off)
{
    Boolean found;

    if (!RowBlockStillHere(rep, row, mh))
	return FALSE;
    if (!CellRowSize(mh, ch))
	return TRUE;			/* the row is gone */
    if (column == 0xffff)
	*off = CellFindCellInRow(mh, ch, 0, &found);
    else
	*off = CellFindNextCellInRow(mh, ch, (byte) column);
    return TRUE;
}

/* what RangeEnumRow, RangeEnumRowBlock and ElementEnum tell */
#define RE_ABORT	1	/* the callback aborted */
#define RE_GONE		2	/* the row block is gone */

/* the callback for the cell at `*off' in the row; *off: the next cell */
static int ElementEnum(RangeEnumParams *rep, word row, MemHandle mh,
		       ChunkHandle ch, word *off, RangeEnumFlags flags)
{
    CellFunctionParameters *cfp = rep->REP_cfp;
    byte *e = CellRowPtr(mh, ch) + *off;
    word column = CAE_COLUMN(e);
    void *cell = NULL;
    Boolean abort;
    RangeEnumFlags f;

    flags &= ~(REF_CELL_ALLOCATED | REF_CELL_FREED | REF_OTHER_ALLOC_OR_FREE);
    if (flags & REF_ROW_FLAGS) {
	rep->REP_flagRow = row;
	rep->REP_rowFlags =
	    ((ColumnArrayHeader *) CellRowPtr(mh, ch))->CAH_rowFlags;
    }
    if (!(flags & REF_NO_LOCK)) {
	CellECCheckCellParams(cfp);
	cell = DBLock(cfp->CFP_file, CAE_GROUP(e), CAE_ITEM(e));
    }
    f = CellRangeEnumCall(rep, row, column, &cell, &abort, flags);
    EC_ERROR_IF(f & REF_CELL_ALLOCATED, CELL_ALREADY_EXISTED_BEFORE);
    CellRangeEnumUnlockCell(rep, f, TRUE, cell);
    if (!abort)
	*off += CAE_SIZE;
    if ((f & (REF_OTHER_ALLOC_OR_FREE | REF_CELL_FREED)) &&
	!ResynchRow(rep, row, mh, ch, column, off))
	return (abort ? RE_ABORT : 0) | RE_GONE;
    return abort ? RE_ABORT : 0;
}

/* the cells of a row (chunk `ch' of row block `mh') in the range */
static int RangeEnumRow(RangeEnumParams *rep, word row, MemHandle mh,
			ChunkHandle ch, RangeEnumFlags flags)
{
    word off = 0;
    int r;

    (void) ResynchRow(rep, row, mh, ch,
		      (word) (rep->REP_bounds.R_left - 1), &off);
    for (;;) {
	if (off >= CellRowSize(mh, ch))
	    return 0;
	if (CAE_COLUMN(CellRowPtr(mh, ch) + off) >
	    (word) rep->REP_bounds.R_right)
	    return 0;
	r = ElementEnum(rep, row, mh, ch, &off, flags);
	if (r)
	    return r;
	if (!CellRowSize(mh, ch))
	    return 0;			/* the row vanished */
    }
}

/* the rows of row block `mh' from `row' on, as far as the range goes */
static int RangeEnumRowBlock(RangeEnumParams *rep, word row, MemHandle mh,
			     RangeEnumFlags flags)
{
    ChunkHandle ch = ComputeRowChunkHandle(MemDeref(mh), row);
    int r;

    do {
	if (row > (word) rep->REP_bounds.R_bottom)
	    return 0;
	if (CellRowSize(mh, ch)) {
	    r = RangeEnumRow(rep, row, mh, ch, flags);
	    if (r)
		return r;
	}
	ch += 2;
	row++;
    } while (row & ROW_TO_ROW_CHUNK_MASK);
    return 0;
}

/* the cells with data, row block by row block */
static Boolean RangeEnumDataCells(CellFunctionParameters *cfp,
				  RangeEnumParams *rep, RangeEnumFlags flags)
{
    word row = rep->REP_bounds.R_top;
    MemHandle mh;
    int r;

    while (row <= (word) rep->REP_bounds.R_bottom) {
	mh = CellLockRowBlock(cfp, row);
	if (mh) {
	    r = RangeEnumRowBlock(rep, row, mh, flags);
	    if (!(r & RE_GONE))
		CellUnlockRowBlock(mh);
	    if (r & RE_ABORT)
		return TRUE;
	}
	row = ComputeNextRowBlockStart(row);
    }
    return FALSE;
}

/*
 * Call params->CREP_params.REP_callback for the cells of REP_bounds:
 * those with data, all (REF_ALL_CELLS), or those of the rows whose flags
 * match REP_matchFlags (REF_MATCH_ROW_FLAGS).  TRUE if the callback
 * aborted.
 */
Boolean _pascal RangeEnum(CellFunctionParameters *cfp,
			  CRangeEnumParams *params, RangeEnumFlags flags)
{
    RangeEnumParams *rep = &params->CREP_params;

    rep->REP_cfp = cfp;
    if (flags & REF_MATCH_ROW_FLAGS)
	return CellRangeEnumRowFlags(cfp, rep, flags);
    if (flags & REF_ALL_CELLS)
	return RangeEnumAllCells(cfp, rep, flags);
    return RangeEnumDataCells(cfp, rep, flags);
}
