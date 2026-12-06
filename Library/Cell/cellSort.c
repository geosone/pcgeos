/*
 * cellSort.c -- after cellSort.asm: RangeSort sorts the rows of a range
 * by the cells of column RSP_active.P_x, or its columns by the cells of
 * row RSP_active.P_y (RSF_SORT_ROWS clear).
 *
 * A block holds the rows (columns) of the range, sorted by comparing
 * their cells with RSP_callback; then the data is reordered to match:
 * the cell entries of a row are swapped between two columns, the cells
 * of the range between two rows.
 *
 * Port32 (CInclude/cell.h): RSP_callback is a C routine, called with
 * the two cells (NULL if a cell does not exist), RangeSortCellExistsFlags
 * and the RangeSortParams; it returns < 0, 0 or > 0 as the first cell
 * sorts before, with or after the second.  The asm sorted with the
 * kernel's ArrayQuickSort, whose callbacks get no pointer of the caller;
 * here a merge sort of its own.  Cells that compare equal keep the order
 * of their rows (columns).  For columns the asm compared the active row
 * with the second column there (a typo), so equal cells came out in an
 * order that depended on the sort; here the columns.
 */
#include "cellInt.h"
#include <string.h>

/* the cell of an entry (a row or column of the range), locked or NULL */
static void *LockEntry(RangeSortParams *rsp, word entry)
{
    if (rsp->RSP_flags & RSF_SORT_ROWS)
	return CellLock(rsp->RSP_cfp, entry, rsp->RSP_active.P_x);
    return CellLock(rsp->RSP_cfp, rsp->RSP_active.P_y, entry);
}

/* RangeSortCompareCallback: entry a against entry b */
static sword Compare(RangeSortParams *rsp, word a, word b)
{
    void *c1 = LockEntry(rsp, a), *c2 = LockEntry(rsp, b);
    RangeSortCellExistsFlags f = 0;
    sword r;

    if (c1)
	f |= RSCEF_FIRST_CELL_EXISTS;
    if (c2)
	f |= RSCEF_SECOND_CELL_EXISTS;
    r = rsp->RSP_callback(c1, c2, f, rsp);
    if (c2)
	CellUnlock(c2);
    if (c1)
	CellUnlock(c1);
    if (!(rsp->RSP_flags & RSF_SORT_ASCENDING))
	r = (sword) (r > 0 ? -1 : r < 0 ? 1 : 0);
    if (!r)
	r = (sword) (a < b ? -1 : a > b ? 1 : 0);
    return r;
}

/* sort n entries of t (tmp: room for n) */
static void MergeSort(RangeSortParams *rsp, word *t, word *tmp, word n)
{
    word half = n / 2, i = 0, j, k = 0;

    if (n < 2)
	return;
    MergeSort(rsp, t, tmp, half);
    MergeSort(rsp, t + half, tmp, (word) (n - half));
    j = half;
    while (i < half && j < n)
	tmp[k++] = Compare(rsp, t[j], t[i]) < 0 ? t[j++] : t[i++];
    while (i < half)
	tmp[k++] = t[i++];
    while (j < n)
	tmp[k++] = t[j++];
    memcpy(t, tmp, n * sizeof(word));
}

/* the first cell of a larger column than `column' (offset in the row) */
word CellFindNextCellInRow(MemHandle mh, ChunkHandle row, byte column)
{
    Boolean found;
    word off = CellFindCellInRow(mh, row, column, &found);

    return found ? (word) (off + CAE_SIZE) : off;
}

/*
 * The cell of column c1 in the row goes to column c2 and that of c2 to
 * c1, as far as they exist.
 */
static void SwapColumns(RangeSortParams *rsp, MemHandle mh, ChunkHandle row,
			word c1, word c2)
{
    Boolean found1, found2;
    word o1 = CellFindCellInRow(mh, row, (byte) c1, &found1), o2, from, to;
    word group, item;
    byte col, *p;

    (void) rsp;
    if (found1) {
	o2 = CellFindCellInRow(mh, row, (byte) c2, &found2);
	if (found2) {
	    p = CellRowPtr(mh, row);
	    group = CAE_GROUP(p + o1);
	    item = CAE_ITEM(p + o1);
	    CAE_SET_GROUP(p + o1, CAE_GROUP(p + o2));
	    CAE_SET_ITEM(p + o1, CAE_ITEM(p + o2));
	    CAE_SET_GROUP(p + o2, group);
	    CAE_SET_ITEM(p + o2, item);
	    VMDirty(mh);
	    return;
	}
	from = o1;			/* c1 exists, goes to c2 */
	to = o2;
	col = (byte) c2;
    } else {
	o2 = CellFindCellInRow(mh, row, (byte) c2, &found2);
	if (!found2)
	    return;
	from = o2;			/* c2 exists, goes to c1 */
	to = o1;
	col = (byte) c1;
    }
    p = CellRowPtr(mh, row);
    if (from != to && from + CAE_SIZE != to) {
	/* ShiftRowData: the entry moves to `to', the others close up */
	group = CAE_GROUP(p + from);
	item = CAE_ITEM(p + from);
	if (from > to) {
	    memmove(p + to + CAE_SIZE, p + to, from - to);
	} else {
	    memmove(p + from, p + from + CAE_SIZE, to - from - CAE_SIZE);
	    to = (word) (to - CAE_SIZE);
	}
	CAE_SET_GROUP(p + to, group);
	CAE_SET_ITEM(p + to, item);
	from = to;
    }
    CAE_COLUMN(p + from) = col;
    VMDirty(mh);
}

/*
 * The bytes of the cells of left..right in the row; *entire: they are
 * all its cells (also when the row does not exist).
 */
static word GetRowRangeSize(RangeSortParams *rsp, word row, Boolean *entire)
{
    MemHandle mh = CellLockRowBlock(rsp->RSP_cfp, row);
    ChunkHandle ch;
    word size = 0, data = 0;
    Boolean found;

    if (mh) {
	ch = CellGetRowPointer(mh, row);
	if (ch) {
	    data = (word) (CellRowSize(mh, ch) - sizeof(ColumnArrayHeader));
	    size = (word) (CellFindNextCellInRow(mh, ch,
					(byte) rsp->RSP_range.R_right) -
			   CellFindCellInRow(mh, ch,
					(byte) rsp->RSP_range.R_left,
					&found));
	}
	CellUnlockRowBlock(mh);
    }
    *entire = size == data;
    return size;
}

/*
 * The row (made if needed, its row block locked: *mh) with `extra' bytes
 * (if > 0) inserted where the range starts; returns that offset.
 */
static word EnsureSpace(RangeSortParams *rsp, word row, sword extra,
			MemHandle *mh, ChunkHandle *ch)
{
    Boolean found;
    word off;

    *mh = CellForceLockRowBlock(rsp->RSP_cfp, row);
    *ch = CellForceGetRowPointer(*mh, row);
    off = CellFindCellInRow(*mh, *ch, (byte) rsp->RSP_range.R_left, &found);
    if (extra > 0) {
	LMemInsertAt(ConstructOptr(*mh, *ch), off, (word) extra);
	VMDirty(*mh);
    }
    return off;
}

/* take `count' bytes (if > 0) out of the row at `off' */
static void RemoveSpace(MemHandle mh, ChunkHandle ch, word off, sword count)
{
    if (count <= 0)
	return;
    LMemDeleteAt(ConstructOptr(mh, ch), off, (word) count);
    VMDirty(mh);
    CellECCheckRowOrder(mh, ch);
}

/* unlock a row's block, or empty the row (and maybe free the block) */
static void UnlockOrDeleteRow(RangeSortParams *rsp, MemHandle mh,
			      ChunkHandle ch, word row)
{
    if (!((ColumnArrayHeader *) CellRowPtr(mh, ch))->CAH_numEntries &&
	CellZeroRow(rsp->RSP_cfp, mh, ch, row))
	return;
    CellUnlockRowBlock(mh);
}

/* the cells of the range in rows r1 and r2 change places */
static void SwapRowRanges(RangeSortParams *rsp, word r1, word r2)
{
    Boolean entire1, entire2;
    word size1 = GetRowRangeSize(rsp, r1, &entire1);
    word size2 = GetRowRangeSize(rsp, r2, &entire2);
    MemHandle mh1, mh2;
    ChunkHandle ch1, ch2;
    word off1, off2, n, i, moved;
    byte *p1, *p2, t;
    ColumnArrayHeader *h1, *h2;

    if (!size1 && !size2)
	return;
    /* each range is made as large as the other, at its start */
    off2 = EnsureSpace(rsp, r2, (sword) (size1 - size2), &mh2, &ch2);
    off1 = EnsureSpace(rsp, r1, (sword) (size2 - size1), &mh1, &ch1);
    /* ExchangeRowData */
    n = size1 > size2 ? size1 : size2;
    p1 = CellRowPtr(mh1, ch1) + off1;
    p2 = CellRowPtr(mh2, ch2) + off2;
    for (i = 0; i < n; i++) {
	t = p1[i];
	p1[i] = p2[i];
	p2[i] = t;
    }
    h1 = (ColumnArrayHeader *) CellRowPtr(mh1, ch1);
    h2 = (ColumnArrayHeader *) CellRowPtr(mh2, ch2);
    if (size2 > size1) {
	moved = (word) ((size2 - size1) / CAE_SIZE);
	h1->CAH_numEntries += moved;
	h2->CAH_numEntries -= moved;
    } else if (size1 > size2) {
	moved = (word) ((size1 - size2) / CAE_SIZE);
	h1->CAH_numEntries -= moved;
	h2->CAH_numEntries += moved;
    }
    VMDirty(mh1);
    VMDirty(mh2);
    /* the room made at the start of each range goes again */
    RemoveSpace(mh1, ch1, off1, (sword) (size1 - size2));
    RemoveSpace(mh2, ch2, off2, (sword) (size2 - size1));
    if (entire1 && entire2) {		/* whole rows: their flags too */
	h1 = (ColumnArrayHeader *) CellRowPtr(mh1, ch1);
	h2 = (ColumnArrayHeader *) CellRowPtr(mh2, ch2);
	i = h1->CAH_rowFlags;
	h1->CAH_rowFlags = h2->CAH_rowFlags;
	h2->CAH_rowFlags = i;
    }
    UnlockOrDeleteRow(rsp, mh1, ch1, r1);
    UnlockOrDeleteRow(rsp, mh2, ch2, r2);
}

/*
 * Put the data in the sorted order of t (entries RSP_base...): entry i
 * of the range gets the data that was at t[i], by swaps; a swap moves
 * the data at t[i] away to i, so it is followed to where it went.
 */
static void ReorderRange(RangeSortParams *rsp, const word *t, word n,
			 MemHandle mh, ChunkHandle row)
{
    word i, j;

    for (i = 0; i < n; i++) {
	j = (word) (t[i] - rsp->RSP_base);
	while (j < i)
	    j = (word) (t[j] - rsp->RSP_base);
	if (j == i)
	    continue;
	if (rsp->RSP_flags & RSF_SORT_ROWS)
	    SwapRowRanges(rsp, t[i], t[j]);
	else
	    SwapColumns(rsp, mh, row, t[i], t[j]);
    }
}

/* the columns: reorder them in each row of the range */
static void ReorderColumns(RangeSortParams *rsp, const word *t, word n)
{
    word row = rsp->RSP_range.R_top;
    MemHandle mh;
    ChunkHandle ch;

    while (row <= (word) rsp->RSP_range.R_bottom) {
	mh = CellLockRowBlock(rsp->RSP_cfp, row);
	if (!mh) {
	    row = ComputeNextRowBlockStart(row);
	    continue;
	}
	ch = CellGetRowPointer(mh, row);
	if (ch) {
	    ReorderRange(rsp, t, n, mh, ch);
	    CellECCheckRowOrder(mh, ch);
	}
	VMUnlock(mh);
	row++;
    }
}

/*
 * Sort the range (see above).  RSE_UNABLE_TO_ALLOC if there was no
 * memory for the sort.
 */
RangeSortError _pascal RangeSort(CellFunctionParameters *cfp,
				 RangeSortParams *rsp)
{
    word first, n, i, *t;
    MemHandle mh, tmh;

    rsp->RSP_cfp = cfp;
    if (rsp->RSP_flags & RSF_SORT_ROWS) {
	first = rsp->RSP_range.R_top;
	n = (word) (rsp->RSP_range.R_bottom - first + 1);
    } else {
	first = rsp->RSP_range.R_left;
	n = (word) (rsp->RSP_range.R_right - first + 1);
    }
    /* the entries, and room to merge them (Port32) */
    mh = MemAlloc((word) (2u * n), HF_SWAPABLE, HAF_LOCK);
    if (!mh)
	return RSE_UNABLE_TO_ALLOC;
    tmh = MemAlloc((word) (2u * n), HF_SWAPABLE, HAF_LOCK);
    if (!tmh) {
	MemFree(mh);
	return RSE_UNABLE_TO_ALLOC;
    }
    t = MemDeref(mh);
    rsp->RSP_base = first;
    rsp->RSP_lockedEntry = NULL;
    for (i = 0; i < n; i++)
	t[i] = (word) (first + i);
    MergeSort(rsp, t, MemDeref(tmh), n);
    MemFree(tmh);
    if (rsp->RSP_flags & RSF_SORT_ROWS)
	ReorderRange(rsp, t, n, 0, 0);
    else
	ReorderColumns(rsp, t, n);
    MemFree(mh);
    return RSE_NO_ERROR;
}
