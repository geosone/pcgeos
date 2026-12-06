/*
 * cellEC.c -- after cellEC.asm: the error checks of the cell library
 * (EC builds).  The checks of segments and of the VM file handle are the
 * kernel's in the C kernel; ECCheckRow's check of the order of the cells
 * in a row never ran in the asm (it compared with a register it did not
 * set): here it does.
 */
#include "cellInt.h"

#if ERROR_CHECK

void CellECCheckRow(word row)
{
    EC_ERROR_IF(row > LARGEST_ROW, ROW_IS_OUT_OF_BOUNDS);
}

void CellECCheckCellParams(const CellFunctionParameters *cfp)
{
    EC_ERROR_IF(!cfp->CFP_file, CELL_PASSED_BAD_FILE);
    EC_ERROR_IF(cfp->CFP_flags & ~(CFPF_DIRTY | CFPF_NO_FREE_COUNT),
		CELL_PASSED_BAD_PARAMS);
}

/* the cells of a row in increasing columns */
void CellECCheckRowOrder(MemHandle mh, ChunkHandle row)
{
    word size = CellRowSize(mh, row), n, off;
    byte *p;

    if (!size)
	return;
    p = CellRowPtr(mh, row);
    n = ((ColumnArrayHeader *) p)->CAH_numEntries;
    EC_ERROR_IF(sizeof(ColumnArrayHeader) + (dword) n * CAE_SIZE != size,
		ROW_ELEMENTS_ARE_NOT_ORDERED);
    for (off = sizeof(ColumnArrayHeader) + CAE_SIZE; n > 1;
	 n--, off += CAE_SIZE)
	EC_ERROR_IF(CAE_COLUMN(p + off) <= CAE_COLUMN(p + off - CAE_SIZE),
		    ROW_ELEMENTS_ARE_NOT_ORDERED);
}

void CellECCheckRange(const Rectangle *r)
{
    EC_ERROR_IF((word) r->R_top > (word) r->R_bottom,
		CELL_PASSED_RANGE_HAS_UNORDERED_ROWS);
    EC_ERROR_IF((word) r->R_left > (word) r->R_right,
		CELL_PASSED_RANGE_HAS_UNORDERED_COLUMNS);
}

#endif
