/*
 * cellCell.c -- after cellCell.asm: the cells, each a DB item of the
 * file named in its row (CellReplace, CellLock, CellGetDBItem), and the
 * extent of the cells (CellGetExtent).
 *
 * Port32: the asm routine (registers) and its C stub (cellC.asm) are one
 * C routine with the interface of CInclude/cell.h.
 */
#include "cellInt.h"
#include <string.h>

/* the DB item of the cell, made (empty, DEFAULT_CELL_SIZE) if needed */
static DBGroupAndItem ForceCellDBItem(CellFunctionParameters *cfp,
				      word row, byte column)
{
    MemHandle mh;
    ChunkHandle ch;
    word off;
    byte *p;
    DBGroupAndItem gi;

    CellECCheckCellParams(cfp);
    mh = CellForceLockRowBlock(cfp, row);
    ch = CellForceGetRowPointer(mh, row);
    off = CellForceFindCellInRow(mh, ch, column, cfp->CFP_file);
    p = CellRowPtr(mh, ch) + off;
    gi = DBCombineGroupAndItem(CAE_GROUP(p), CAE_ITEM(p));
    VMUnlock(mh);
    return gi;
}

/* the DB item of the cell: FALSE if there is no such cell */
Boolean CellCheckCellDBItem(CellFunctionParameters *cfp, word row,
			    byte column, DBGroup *group, DBItem *item)
{
    MemHandle mh;
    ChunkHandle ch;
    word off;
    Boolean found = FALSE;
    byte *p;

    CellECCheckCellParams(cfp);
    mh = CellLockRowBlock(cfp, row);
    if (!mh)
	return FALSE;
    ch = CellGetRowPointer(mh, row);
    if (ch) {
	off = CellFindCellInRow(mh, ch, column, &found);
	if (found) {
	    p = CellRowPtr(mh, ch) + off;
	    *group = CAE_GROUP(p);
	    *item = CAE_ITEM(p);
	}
    }
    VMUnlock(mh);
    return found;
}

/*
 * Set the data of a cell, making it if needed; size 0 removes the cell
 * (and its row and row block when they become empty).
 */
void _pascal CellReplace(CellFunctionParameters *cfp, word row,
			 word column, const void *cellData, word size)
{
    DBGroupAndItem gi;
    DBGroup group;
    DBItem item;
    void *p;

    CellECCheckRow(row);
    EC_ERROR_IF(size > 0x4000, CELL_PASSED_SIZE_IS_TOO_LARGE);
    CellECCheckCellParams(cfp);
    if (size) {
	gi = ForceCellDBItem(cfp, row, (byte) column);
	DBReAlloc(cfp->CFP_file, DBGroupFromGroupAndItem(gi),
		  DBItemFromGroupAndItem(gi), size);
	p = DBLock(cfp->CFP_file, DBGroupFromGroupAndItem(gi),
		   DBItemFromGroupAndItem(gi));
	memcpy(p, cellData, size);
	DBUnlock(p);
	return;
    }
    if (!CellCheckCellDBItem(cfp, row, (byte) column, &group, &item))
	return;
    DBFree(cfp->CFP_file, group, item);
    CellRowDeleteCell(cfp, row, (byte) column);
}

/*
 * The data of a cell, locked (CellUnlock), or NULL if there is no such
 * cell (the asm: carry clear; its C stub: NULL).
 */
void * _pascal CellLock(CellFunctionParameters *cfp, word row, word column)
{
    DBGroup group;
    DBItem item;

    CellECCheckRow(row);
    if (!CellCheckCellDBItem(cfp, row, (byte) column, &group, &item))
	return NULL;
    CellECCheckCellParams(cfp);
    return DBLock(cfp->CFP_file, group, item);
}

/*
 * The DB item of a cell.  Port32: 0 if there is no such cell (the asm
 * returned carry clear and left ax and di as they were).
 */
DBGroupAndItem _pascal CellGetDBItem(CellFunctionParameters *cfp, word row,
				     byte column)
{
    DBGroup group;
    DBItem item;

    CellECCheckRow(row);
    if (!CellCheckCellDBItem(cfp, row, column, &group, &item))
	return 0;
    return DBCombineGroupAndItem(group, item);
}

/* CellGetExtent's callback: the bounds so far, top -1 before a cell */
static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
CGE_callback(RangeEnumCallbackParams p)
{
    Rectangle *r = p.RECP_params->REP_locals;

    if (r->R_top == (sword) -1) {
	r->R_top = r->R_bottom = p.RECP_row;
	r->R_left = r->R_right = p.RECP_column;
    } else {
	if ((word) r->R_top > p.RECP_row)
	    r->R_top = p.RECP_row;
	if ((word) r->R_bottom < p.RECP_row)
	    r->R_bottom = p.RECP_row;
	if ((word) r->R_left > p.RECP_column)
	    r->R_left = p.RECP_column;
	if ((word) r->R_right < p.RECP_column)
	    r->R_right = p.RECP_column;
    }
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(FALSE, p.RECP_rangeFlags);
}

/*
 * The smallest range holding all cells of the visible rows, in
 * rep->REP_bounds; all -1 if there are none.  Port32: the asm also
 * replaced the callback of the caller's RangeEnumParams (it enumerated
 * with them); here only the bounds change.
 */
void _pascal CellGetExtent(CellFunctionParameters *cfp, RangeEnumParams *rep)
{
    CRangeEnumParams crep;
    Rectangle r;

    CellECCheckCellParams(cfp);
    memset(&crep, 0, sizeof(crep));
    r.R_top = -1;
    crep.CREP_params.REP_bounds.R_top = 0;
    crep.CREP_params.REP_bounds.R_left = 0;
    crep.CREP_params.REP_bounds.R_bottom = LARGEST_VISIBLE_ROW;
    crep.CREP_params.REP_bounds.R_right = LARGEST_COLUMN;
    crep.CREP_params.REP_callback = CGE_callback;
    crep.CREP_params.REP_locals = &r;
    (void) RangeEnum(cfp, &crep, 0);
    if (r.R_top == (sword) -1)
	r.R_left = r.R_right = r.R_bottom = -1;
    rep->REP_bounds = r;
}
