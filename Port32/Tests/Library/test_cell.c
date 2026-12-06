/*
 * test_cell.c -- the cell library (Library/Cell, cell.geo) in the C
 * kernel, each routine taken by its entry number (cell.gp's), on a VM
 * file of the GEOS top directory CELLTOP next to the program:
 *   - no cells: CellLock NULL, RangeExists FALSE, CellGetExtent all -1;
 *   - cells made, read back, resized, removed (CellReplace, CellLock,
 *     CellLockGetRef, CellGetDBItem), in several row blocks, the last
 *     row and column among them; a row block goes with its last cell;
 *   - RangeExists and CellGetExtent (the visible rows only);
 *   - RangeEnum: the cells with data in order, all cells (REF_ALL_CELLS)
 *     with NULL for those without data, REF_NO_LOCK, an abort, a
 *     callback that frees every cell it is called for (the row blocks
 *     go during the enumeration), one that makes the cell it is called
 *     for (REF_CELL_ALLOCATED, REP_cellData);
 *   - the row flags: RowSetFlags, RowGetFlags, REF_ROW_FLAGS with
 *     REF_ROW_FLAGS_MODIFIED, REF_MATCH_ROW_FLAGS (a flag, and 0);
 *   - RangeInsert: columns right and back, whole rows down across row
 *     blocks and back up, the cells of a column range of rows;
 *   - RangeSort: rows ascending and descending (whole rows with their
 *     flags, equal cells in their order), columns, empty cells;
 *   - all of it written, the file closed and opened again (the row
 *     blocks in the DOS16 LMem layout, empty rows included) and read.
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <dbase.h>
#include <cell.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char cell_geode[];
extern const unsigned long cell_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the entries (cell.gp) */
enum {
    E_CELLREPLACE, E_CELLGETDBITEM, E_CELLLOCK, E_CELLGETEXTENT,
    E_RANGEEXISTS, E_RANGEINSERT, E_RANGESORT, E_RANGEENUM,
    E_ROWGETFLAGS, E_ROWSETFLAGS,
    E_CELLLOCK_C, E_CELLREPLACE_C, E_CELLLOCKGETREF, E_ROWGETFLAGS_C,
    E_ROWSETFLAGS_C, E_RANGEEXISTS_C, E_RANGEENUM_C
};

static GeodeHandle lib;

static void *Entry(word n)
{
    void *p = ProcGetLibraryEntry(lib, n);

    CHECK(p != NULL);
    return p;
}

static void (*xCellReplace)(CellFunctionParameters *, word, word,
			    const void *, word);
static void *(*xCellLock)(CellFunctionParameters *, word, word);
static void *(*xCellLockGetRef)(CellFunctionParameters *, word, word,
				optr *);
static DBGroupAndItem (*xCellGetDBItem)(CellFunctionParameters *, word,
					byte);
static void (*xCellGetExtent)(CellFunctionParameters *, RangeEnumParams *);
static Boolean (*xRangeExists)(CellFunctionParameters *, word, word, word,
			       word);
static void (*xRangeInsert)(CellFunctionParameters *, RangeInsertParams *);
static RangeSortError (*xRangeSort)(CellFunctionParameters *,
				    RangeSortParams *);
static Boolean (*xRangeEnum)(CellFunctionParameters *, CRangeEnumParams *,
			     RangeEnumFlags);
static dword (*xRowGetFlags)(CellFunctionParameters *, word);
static dword (*xRowSetFlags)(CellFunctionParameters *, word, word);

static CellFunctionParameters cfp;

/* what RowGetFlags/RowSetFlags return for an existing row (TRUE: -1) */
#define ROWF(f)		(((dword) (word) TRUE << 16) | (f))

/* a cell holding the word v (and a tail to make it larger) */
static void SetCell(word row, word column, word v)
{
    xCellReplace(&cfp, row, column, &v, sizeof(v));
}

/* the word of a cell, 0xdead if there is none */
static word GetCell(word row, word column)
{
    word *p = xCellLock(&cfp, row, column), v;

    if (!p)
	return 0xdead;
    v = *p;
    CellUnlock(p);
    return v;
}

static void Clear(word row, word column)
{
    xCellReplace(&cfp, row, column, NULL, 0);
}

static word RowBlocks(void)
{
    word i, n = 0;

    for (i = 0; i < N_ROW_BLOCKS; i++)
	if (cfp.CFP_rowBlocks[i])
	    n++;
    return n;
}

/* ------------------------------------------------------------------ */
/* RangeEnum callbacks; REP_locals: a log of the cells seen */

typedef struct {
    word	n;
    word	row[64], column[64], value[64];
    Boolean	data[64];
    word	stopAfter;	/* abort at this call (0: never) */
} Log;

static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
LogCallback(RangeEnumCallbackParams p)
{
    Log *l = p.RECP_params->REP_locals;
    word i = l->n;

    if (i < 64) {
	l->row[i] = p.RECP_row;
	l->column[i] = p.RECP_column;
	l->data[i] = p.RECP_cellData != NULL;
	l->value[i] = p.RECP_cellData ? *(word *) p.RECP_cellData : 0;
    }
    l->n++;
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(l->stopAfter == l->n,
					    p.RECP_rangeFlags);
}

static Boolean Enum(Log *l, sword top, sword left, sword bottom,
		    sword right, RangeEnumFlags f)
{
    CRangeEnumParams crep;

    memset(&crep, 0, sizeof(crep));
    crep.CREP_params.REP_bounds.R_top = top;
    crep.CREP_params.REP_bounds.R_left = left;
    crep.CREP_params.REP_bounds.R_bottom = bottom;
    crep.CREP_params.REP_bounds.R_right = right;
    crep.CREP_params.REP_callback = LogCallback;
    crep.CREP_params.REP_locals = l;
    return xRangeEnum(&cfp, &crep, f);
}

/* frees the cell it is called for */
static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
FreeCallback(RangeEnumCallbackParams p)
{
    word *count = p.RECP_params->REP_locals;

    if (p.RECP_cellData)
	CellUnlock(p.RECP_cellData);
    Clear(p.RECP_row, p.RECP_column);
    (*count)++;
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(FALSE,
					    p.RECP_rangeFlags | REF_CELL_FREED);
}

/* makes the cell it is called for if it has none */
static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
MakeCallback(RangeEnumCallbackParams p)
{
    if (p.RECP_cellData)
	return RANGE_ENUM_CALLBACK_RETURN_VALUE(FALSE, p.RECP_rangeFlags);
    SetCell(p.RECP_row, p.RECP_column,
	    (word) (p.RECP_row * 256 + p.RECP_column));
    p.RECP_params->REP_cellData = xCellLock(&cfp, p.RECP_row,
					      p.RECP_column);
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(FALSE,
				    p.RECP_rangeFlags | REF_CELL_ALLOCATED);
}

/* sets the row flags to 0x40 (REF_ROW_FLAGS) */
static RANGE_ENUM_CALLBACK_RETURN_TYPE _pascal
FlagCallback(RangeEnumCallbackParams p)
{
    word *seen = p.RECP_params->REP_locals;

    *seen |= p.RECP_params->REP_rowFlags;
    p.RECP_params->REP_rowFlags = 0x40;
    return RANGE_ENUM_CALLBACK_RETURN_VALUE(FALSE,
			    p.RECP_rangeFlags | REF_ROW_FLAGS_MODIFIED);
}

/* RangeSort: the words of the cells, empty cells last */
static sword SortCallback(const void *c1, const void *c2,
			  RangeSortCellExistsFlags f, RangeSortParams *rsp)
{
    word a, b;

    (void) rsp;
    if (!(f & RSCEF_FIRST_CELL_EXISTS))
	return (sword) ((f & RSCEF_SECOND_CELL_EXISTS) ? 1 : 0);
    if (!(f & RSCEF_SECOND_CELL_EXISTS))
	return -1;
    a = *(const word *) c1;
    b = *(const word *) c2;
    return (sword) (a < b ? -1 : a > b ? 1 : 0);
}

static void Sort(sword top, sword left, sword bottom, sword right,
		 sword activeRow, sword activeColumn, RangeSortFlags f)
{
    RangeSortParams rsp;

    memset(&rsp, 0, sizeof(rsp));
    rsp.RSP_range.R_top = top;
    rsp.RSP_range.R_left = left;
    rsp.RSP_range.R_bottom = bottom;
    rsp.RSP_range.R_right = right;
    rsp.RSP_active.P_x = activeColumn;
    rsp.RSP_active.P_y = activeRow;
    rsp.RSP_callback = SortCallback;
    rsp.RSP_flags = f;
    CHECK(xRangeSort(&cfp, &rsp) == RSE_NO_ERROR);
}

static void Insert(sword top, sword left, sword bottom, sword right,
		   sword dx, sword dy)
{
    RangeInsertParams rip;

    memset(&rip, 0, sizeof(rip));
    rip.RIP_bounds.R_top = top;
    rip.RIP_bounds.R_left = left;
    rip.RIP_bounds.R_bottom = bottom;
    rip.RIP_bounds.R_right = right;
    rip.RIP_delta.P_x = dx;
    rip.RIP_delta.P_y = dy;
    xRangeInsert(&cfp, &rip);
}

/* ------------------------------------------------------------------ */

static void TestCells(void)
{
    RangeEnumParams rep;
    optr ref;
    byte big[300], *p;
    word i;

    CHECK(xCellLock(&cfp, 0, 0) == NULL);
    CHECK(!xRangeExists(&cfp, 0, 0, LARGEST_ROW, LARGEST_COLUMN));
    memset(&rep, 0, sizeof(rep));
    xCellGetExtent(&cfp, &rep);
    CHECK(rep.REP_bounds.R_top == -1 && rep.REP_bounds.R_left == -1 &&
	  rep.REP_bounds.R_bottom == -1 && rep.REP_bounds.R_right == -1);
    CHECK(xRowGetFlags(&cfp, 5) == 0);

    SetCell(0, 0, 100);
    SetCell(0, 5, 105);
    SetCell(3, 2, 302);
    SetCell(40, 7, 4007);
    SetCell(LARGEST_ROW, LARGEST_COLUMN, 0xbeef);
    CHECK(RowBlocks() == 3);
    CHECK(GetCell(0, 0) == 100 && GetCell(0, 5) == 105 &&
	  GetCell(3, 2) == 302 && GetCell(40, 7) == 4007 &&
	  GetCell(LARGEST_ROW, LARGEST_COLUMN) == 0xbeef);
    CHECK(GetCell(0, 1) == 0xdead && GetCell(1, 0) == 0xdead &&
	  GetCell(41, 7) == 0xdead);
    CHECK(xCellGetDBItem(&cfp, 3, 2) != 0 && xCellGetDBItem(&cfp, 3, 3) == 0);
    /* the C entries are the same routines */
    CHECK(Entry(E_CELLLOCK_C) == Entry(E_CELLLOCK) &&
	  Entry(E_CELLREPLACE_C) == Entry(E_CELLREPLACE) &&
	  Entry(E_ROWGETFLAGS_C) == Entry(E_ROWGETFLAGS) &&
	  Entry(E_ROWSETFLAGS_C) == Entry(E_ROWSETFLAGS) &&
	  Entry(E_RANGEEXISTS_C) == Entry(E_RANGEEXISTS) &&
	  Entry(E_RANGEENUM_C) == Entry(E_RANGEENUM));

    /* resized: a large cell, then small again */
    for (i = 0; i < sizeof(big); i++)
	big[i] = (byte) i;
    xCellReplace(&cfp, 3, 2, big, sizeof(big));
    p = xCellLockGetRef(&cfp, 3, 2, &ref);
    CHECK(p != NULL && p[0] == 0 && p[299] == (byte) 299);
    CHECK(p == DBDeref(ref));
    CellUnlock(p);
    CHECK(xCellLockGetRef(&cfp, 3, 3, &ref) == NULL);
    SetCell(3, 2, 302);
    CHECK(GetCell(3, 2) == 302);

    CHECK(xRangeExists(&cfp, 0, 1, 2, 5));
    CHECK(!xRangeExists(&cfp, 0, 1, 2, 4));
    CHECK(xRangeExists(&cfp, 4, 0, LARGEST_ROW, LARGEST_COLUMN));
    CHECK(!xRangeExists(&cfp, 41, 0, LARGEST_ROW - 1, LARGEST_COLUMN));
    xCellGetExtent(&cfp, &rep);
    CHECK(rep.REP_bounds.R_top == 0 && rep.REP_bounds.R_left == 0 &&
	  rep.REP_bounds.R_bottom == 40 && rep.REP_bounds.R_right == 7);

    /* the last cell of a row block takes the block along */
    Clear(LARGEST_ROW, LARGEST_COLUMN);
    CHECK(RowBlocks() == 2);
    Clear(LARGEST_ROW, LARGEST_COLUMN);		/* none: nothing */
    CHECK(GetCell(LARGEST_ROW, LARGEST_COLUMN) == 0xdead);
}

static void TestEnum(void)
{
    Log l;
    word count = 0, seen = 0;
    CRangeEnumParams crep;

    memset(&l, 0, sizeof(l));
    CHECK(!Enum(&l, 0, 0, LARGEST_ROW, LARGEST_COLUMN, 0));
    CHECK(l.n == 4);
    CHECK(l.row[0] == 0 && l.column[0] == 0 && l.value[0] == 100 &&
	  l.row[1] == 0 && l.column[1] == 5 && l.value[1] == 105 &&
	  l.row[2] == 3 && l.column[2] == 2 && l.value[2] == 302 &&
	  l.row[3] == 40 && l.column[3] == 7 && l.value[3] == 4007);
    /* part of a row */
    memset(&l, 0, sizeof(l));
    Enum(&l, 0, 1, 3, 5, 0);
    CHECK(l.n == 2 && l.column[0] == 5 && l.column[1] == 2);
    /* all cells */
    memset(&l, 0, sizeof(l));
    Enum(&l, 2, 1, 3, 3, REF_ALL_CELLS);
    CHECK(l.n == 6 && l.row[0] == 2 && l.column[0] == 1 && !l.data[0] &&
	  l.row[4] == 3 && l.column[4] == 2 && l.data[4] &&
	  l.value[4] == 302 && !l.data[5]);
    /* not locked */
    memset(&l, 0, sizeof(l));
    Enum(&l, 0, 0, 50, 10, REF_NO_LOCK);
    CHECK(l.n == 4 && !l.data[0] && !l.data[3]);
    /* abort at the second */
    memset(&l, 0, sizeof(l));
    l.stopAfter = 2;
    CHECK(Enum(&l, 0, 0, 50, 10, 0));
    CHECK(l.n == 2);
    l.n = 0;
    l.stopAfter = 3;
    CHECK(Enum(&l, 0, 0, 50, 10, REF_ALL_CELLS));
    CHECK(l.n == 3);

    /* make the cells of a small range */
    memset(&crep, 0, sizeof(crep));
    crep.CREP_params.REP_bounds.R_top = 100;
    crep.CREP_params.REP_bounds.R_left = 10;
    crep.CREP_params.REP_bounds.R_bottom = 101;
    crep.CREP_params.REP_bounds.R_right = 11;
    crep.CREP_params.REP_callback = MakeCallback;
    CHECK(!xRangeEnum(&cfp, &crep, REF_ALL_CELLS));
    CHECK(GetCell(100, 10) == 100 * 256 + 10 &&
	  GetCell(101, 11) == 101 * 256 + 11);
    CHECK(RowBlocks() == 3);
    /* and free them all again: their row block goes during the enum */
    crep.CREP_params.REP_bounds.R_top = 96;
    crep.CREP_params.REP_bounds.R_bottom = 200;
    crep.CREP_params.REP_bounds.R_left = 0;
    crep.CREP_params.REP_bounds.R_right = LARGEST_COLUMN;
    crep.CREP_params.REP_callback = FreeCallback;
    crep.CREP_params.REP_locals = &count;
    CHECK(!xRangeEnum(&cfp, &crep, 0));
    CHECK(count == 4 && RowBlocks() == 2);
    CHECK(GetCell(100, 10) == 0xdead);

    /* row flags */
    CHECK(xRowSetFlags(&cfp, 3, 0x11) == ROWF(0x11));
    CHECK(xRowGetFlags(&cfp, 3) == ROWF(0x11));
    CHECK(xRowGetFlags(&cfp, 0) == ROWF(0));
    CHECK(xRowSetFlags(&cfp, 200, 1) >> 16 == 0);	/* no row block */
    memset(&l, 0, sizeof(l));
    crep.CREP_params.REP_bounds.R_top = 0;
    crep.CREP_params.REP_bounds.R_bottom = 50;
    crep.CREP_params.REP_bounds.R_left = 1;
    crep.CREP_params.REP_bounds.R_right = 2;
    crep.CREP_params.REP_callback = LogCallback;
    crep.CREP_params.REP_locals = &l;
    crep.CREP_params.REP_matchFlags = 0x10;
    CHECK(!xRangeEnum(&cfp, &crep, REF_MATCH_ROW_FLAGS));
    CHECK(l.n == 2 && l.row[0] == 3 && l.column[0] == 1 && !l.data[0] &&
	  l.column[1] == 2 && l.data[1]);
    memset(&l, 0, sizeof(l));
    crep.CREP_params.REP_matchFlags = 0;	/* the rows with flags 0 */
    CHECK(!xRangeEnum(&cfp, &crep, REF_MATCH_ROW_FLAGS));
    CHECK(l.n == 4 && l.row[0] == 0 && l.row[2] == 40);
    crep.CREP_params.REP_callback = FlagCallback;
    crep.CREP_params.REP_locals = &seen;
    crep.CREP_params.REP_bounds.R_left = 0;
    crep.CREP_params.REP_bounds.R_right = LARGEST_COLUMN;
    CHECK(!xRangeEnum(&cfp, &crep, REF_ROW_FLAGS));
    /* row 3's flags, and 0x40 of row 0 set at its first cell */
    CHECK(seen == 0x51);
    CHECK(xRowGetFlags(&cfp, 3) == ROWF(0x40) && xRowGetFlags(&cfp, 0) ==
	  ROWF(0x40) && xRowGetFlags(&cfp, 40) == ROWF(0x40));
    xRowSetFlags(&cfp, 0, 0);
    xRowSetFlags(&cfp, 3, 0);
    xRowSetFlags(&cfp, 40, 0);
}

static void TestInsert(void)
{
    /* columns from 2 on, rows 0..50, three to the right and back */
    Insert(0, 2, 50, LARGEST_COLUMN, 3, 0);
    CHECK(GetCell(0, 0) == 100 && GetCell(0, 8) == 105 &&
	  GetCell(3, 5) == 302 && GetCell(40, 10) == 4007 &&
	  GetCell(0, 5) == 0xdead);
    Insert(0, 5, 50, LARGEST_COLUMN, -3, 0);
    CHECK(GetCell(0, 5) == 105 && GetCell(3, 2) == 302 &&
	  GetCell(40, 7) == 4007);

    /* whole rows 0..40 down by 30: across row blocks */
    Insert(0, 0, 40, LARGEST_COLUMN, 0, 30);
    CHECK(GetCell(30, 0) == 100 && GetCell(30, 5) == 105 &&
	  GetCell(33, 2) == 302 && GetCell(70, 7) == 4007);
    CHECK(GetCell(0, 0) == 0xdead && GetCell(3, 2) == 0xdead &&
	  GetCell(40, 7) == 0xdead);
    CHECK(RowBlocks() == 3);			/* rows 30, 33 and 70 */
    /* and up again */
    Insert(30, 0, 70, LARGEST_COLUMN, 0, -30);
    CHECK(GetCell(0, 0) == 100 && GetCell(0, 5) == 105 &&
	  GetCell(3, 2) == 302 && GetCell(40, 7) == 4007);
    CHECK(GetCell(30, 0) == 0xdead && GetCell(70, 7) == 0xdead);
    /* within a row block, two rows down */
    Insert(0, 0, 3, LARGEST_COLUMN, 0, 2);
    CHECK(GetCell(2, 0) == 100 && GetCell(5, 2) == 302 &&
	  GetCell(0, 0) == 0xdead);
    Insert(2, 0, 5, LARGEST_COLUMN, 0, -2);
    CHECK(GetCell(0, 0) == 100 && GetCell(3, 2) == 302);

    /* the cells of columns 0..2 of rows 0..3 one row down: (0,5) stays */
    Insert(0, 0, 3, 2, 0, 1);
    CHECK(GetCell(1, 0) == 100 && GetCell(0, 5) == 105 &&
	  GetCell(4, 2) == 302 && GetCell(0, 0) == 0xdead &&
	  GetCell(3, 2) == 0xdead);
    Insert(1, 0, 4, 2, 0, -1);
    CHECK(GetCell(0, 0) == 100 && GetCell(0, 5) == 105 &&
	  GetCell(3, 2) == 302 && GetCell(4, 2) == 0xdead);
    /* a partial row moved into another row block, its old one empty */
    Insert(40, 7, 40, 7, 0, 30);
    CHECK(GetCell(70, 7) == 4007 && GetCell(40, 7) == 0xdead);
    Insert(70, 7, 70, 7, 0, -30);
    CHECK(GetCell(40, 7) == 4007);
}

static void TestSort(void)
{
    word r, c;
    static const word v[6] = { 50, 10, 40, 10, 30, 20 };

    /* rows 200..205, the key in column 1, data beside it */
    for (r = 0; r < 6; r++) {
	SetCell((word) (200 + r), 1, v[r]);
	SetCell((word) (200 + r), 2, (word) (1000 + r));
    }
    xRowSetFlags(&cfp, 200, 0x77);		/* the row of 50 */
    Clear(203, 2);				/* a row without data cell */
    SetCell(206, 2, 1006);			/* and one without key */
    Sort(200, 0, 206, 4, 0, 1, RSF_SORT_ROWS | RSF_SORT_ASCENDING);
    CHECK(GetCell(200, 1) == 10 && GetCell(200, 2) == 1001 &&
	  GetCell(201, 1) == 10 && GetCell(201, 2) == 0xdead &&
	  GetCell(202, 1) == 20 && GetCell(202, 2) == 1005 &&
	  GetCell(203, 1) == 30 && GetCell(203, 2) == 1004 &&
	  GetCell(204, 1) == 40 && GetCell(204, 2) == 1002 &&
	  GetCell(205, 1) == 50 && GetCell(205, 2) == 1000 &&
	  GetCell(206, 1) == 0xdead && GetCell(206, 2) == 1006);
    CHECK((word) xRowGetFlags(&cfp, 205) == 0x77 &&
	  (word) xRowGetFlags(&cfp, 200) == 0);
    Sort(200, 1, 205, 2, 0, 1, RSF_SORT_ROWS);	/* descending */
    CHECK(GetCell(200, 1) == 50 && GetCell(200, 2) == 1000 &&
	  GetCell(203, 1) == 20 && GetCell(204, 1) == 10 &&
	  GetCell(204, 2) == 1001 && GetCell(205, 1) == 10 &&
	  GetCell(205, 2) == 0xdead);
    /* columns 1..2 hold all cells of these rows: the flags go along */
    CHECK((word) xRowGetFlags(&cfp, 200) == 0x77);
    /* columns 2..2 do not: the flags stay */
    Sort(200, 2, 202, 2, 0, 2, RSF_SORT_ROWS | RSF_SORT_ASCENDING);
    CHECK(GetCell(200, 2) == 1000 && GetCell(201, 2) == 1002 &&
	  GetCell(202, 2) == 1004 && GetCell(200, 1) == 50 &&
	  (word) xRowGetFlags(&cfp, 200) == 0x77);

    /* columns 10..14 of row 300 by row 300, row 301 along */
    for (c = 0; c < 5; c++) {
	if (c != 2)
	    SetCell(300, (word) (10 + c), (word) (9 - c * 2));
	SetCell(301, (word) (10 + c), (word) (c + 1));
    }
    Sort(300, 10, 301, 14, 300, 0, RSF_SORT_ASCENDING);
    CHECK(GetCell(300, 10) == 1 && GetCell(301, 10) == 5 &&
	  GetCell(300, 11) == 3 && GetCell(301, 11) == 4 &&
	  GetCell(300, 12) == 7 && GetCell(301, 12) == 2 &&
	  GetCell(300, 13) == 9 && GetCell(301, 13) == 1 &&
	  GetCell(300, 14) == 0xdead && GetCell(301, 14) == 3);
    for (r = 200; r <= 206; r++)
	for (c = 0; c < 5; c++)
	    Clear(r, c);
    for (c = 10; c < 15; c++) {
	Clear(300, c);
	Clear(301, c);
    }
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    VMFileHandle vm;
    Log l;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "CELLTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/cell.geo", cell_geode, cell_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("cell.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("cell.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    xCellReplace = Entry(E_CELLREPLACE);
    xCellGetDBItem = Entry(E_CELLGETDBITEM);
    xCellLock = Entry(E_CELLLOCK);
    xCellGetExtent = Entry(E_CELLGETEXTENT);
    xRangeExists = Entry(E_RANGEEXISTS);
    xRangeInsert = Entry(E_RANGEINSERT);
    xRangeSort = Entry(E_RANGESORT);
    xRangeEnum = Entry(E_RANGEENUM);
    xRowGetFlags = Entry(E_ROWGETFLAGS);
    xRowSetFlags = Entry(E_ROWSETFLAGS);
    xCellLockGetRef = Entry(E_CELLLOCKGETREF);

    FileSetStandardPath(SP_TOP);
    FileDelete("CELL.VM");
    vm = VMOpen("CELL.VM", 0, VMO_CREATE_ONLY, 0);
    CHECK(vm != 0);
    cfp.CFP_file = vm;
    TestCells();
    TestEnum();
    TestInsert();
    TestSort();

    /* written, closed, opened again */
    CHECK(VMClose(vm, FALSE) == 0);
    vm = VMOpen("CELL.VM", 0, VMO_OPEN, 0);
    CHECK(vm != 0);
    cfp.CFP_file = vm;
    CHECK(RowBlocks() == 2);
    CHECK(GetCell(0, 0) == 100 && GetCell(0, 5) == 105 &&
	  GetCell(3, 2) == 302 && GetCell(40, 7) == 4007);
    memset(&l, 0, sizeof(l));
    Enum(&l, 0, 0, LARGEST_ROW, LARGEST_COLUMN, 0);
    CHECK(l.n == 4);
    SetCell(1, 1, 101);				/* an empty row of the file */
    CHECK(GetCell(1, 1) == 101);
    Clear(1, 1);
    CHECK(VMClose(vm, FALSE) == 0);

    printf(fails ? "FAILED\n" : "all passed\n");
    return fails ? 1 : 0;
}
