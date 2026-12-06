/*
 * cellFlags.c -- after cellFlags.asm: the flags of a row (a word in its
 * ColumnArrayHeader, the application's) and RangeEnum over the rows
 * whose flags match.
 *
 * Port32: RowGetFlags and RowSetFlags return what the C stubs did: the
 * flags in the low word, TRUE in the high word if the row exists.
 */
#include "cellInt.h"

/* the flags of the row (0 if the row does not exist) */
dword _pascal RowGetFlags(CellFunctionParameters *cfp, word rowNum)
{
    MemHandle mh;
    ChunkHandle ch;
    word flags = 0;
    Boolean exists = FALSE;

    CellECCheckCellParams(cfp);
    mh = CellLockRowBlock(cfp, rowNum);
    if (!mh)
	return 0;
    ch = CellGetRowPointer(mh, rowNum);
    if (ch) {
	flags = ((ColumnArrayHeader *) CellRowPtr(mh, ch))->CAH_rowFlags;
	exists = TRUE;
    }
    CellUnlockRowBlock(mh);
    return ((dword) exists << 16) | flags;
}

/* set the flags of the row; nothing if there is no row block */
dword _pascal RowSetFlags(CellFunctionParameters *cfp, word rowNum,
			  word flags)
{
    MemHandle mh;
    ChunkHandle ch;
    ColumnArrayHeader *cah;

    CellECCheckCellParams(cfp);
    mh = CellLockRowBlock(cfp, rowNum);
    if (!mh)
	return flags;
    ch = CellGetRowPointer(mh, rowNum);
    EC_ERROR_IF(!ch, ROW_BLOCK_MUST_EXIST);
    if (!ch) {				/* (the asm took the empty chunk) */
	VMUnlock(mh);
	return flags;
    }
    cah = (ColumnArrayHeader *) CellRowPtr(mh, ch);
    if (cah->CAH_rowFlags != flags) {
	cah->CAH_rowFlags = flags;
	VMDirty(mh);
    }
    VMUnlock(mh);
    return ((dword) TRUE << 16) | flags;
}

/*
 * REF_MATCH_ROW_FLAGS: every cell (existing or not) of the rows that
 * exist and whose flags have a bit of REP_matchFlags; REP_matchFlags 0:
 * the rows whose flags are 0.
 */
Boolean CellRangeEnumRowFlags(CellFunctionParameters *cfp,
			      RangeEnumParams *rep, RangeEnumFlags flags)
{
    word row = rep->REP_bounds.R_top, column, rf;
    MemHandle mh;
    ChunkHandle ch;
    void *cell;
    Boolean exists, abort, doCell;
    RangeEnumFlags f;

    CellECCheckCellParams(cfp);
    while (row <= (word) rep->REP_bounds.R_bottom) {
	for (column = rep->REP_bounds.R_left;
	     column <= (word) rep->REP_bounds.R_right; column++) {
	    mh = CellLockRowBlock(cfp, row);
	    if (!mh) {
		row = ComputeNextRowBlockStart(row);
		goto nextRowBlock;
	    }
	    ch = CellGetRowPointer(mh, row);
	    doCell = FALSE;
	    if (ch) {
		rf = ((ColumnArrayHeader *) CellRowPtr(mh, ch))->CAH_rowFlags;
		doCell = (rf & rep->REP_matchFlags) ||
			 (!rep->REP_matchFlags && !rf);
	    }
	    CellUnlockRowBlock(mh);
	    if (!doCell)
		break;
	    exists = CellRangeEnumLockCell(cfp, rep, row, column, flags,
					   &cell);
	    f = CellRangeEnumCall(rep, row, column, &cell, &abort, flags);
	    CellRangeEnumUnlockCell(rep, f, exists, cell);
	    if (abort)
		return TRUE;
	}
	row++;
nextRowBlock:
	;
    }
    return FALSE;
}
