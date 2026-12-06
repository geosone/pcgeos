/*
 * cellC.c -- after cellC.asm: the C stubs.  On Port32 the asm routines
 * are C routines with the stubs' interface (cellCell.c, cellRange.c,
 * cellFlags.c); left here is the one routine only C had.
 */
#include "cellInt.h"

/*
 * The data of a cell, locked, and in *ref the optr of its chunk (for
 * DBDeref after the block moved); NULL if there is no such cell.
 */
void * _pascal CellLockGetRef(CellFunctionParameters *cfp, word row,
			      word column, optr *ref)
{
    DBGroup group;
    DBItem item;

    CellECCheckRow(row);
    if (!CellCheckCellDBItem(cfp, row, (byte) column, &group, &item))
	return NULL;
    CellECCheckCellParams(cfp);
    return DBLockGetRef(cfp->CFP_file, group, item, ref);
}
