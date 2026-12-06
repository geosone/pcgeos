/*
 * cellInt.h -- the routines the files of the cell library share (the
 * asm's near routines of CellCode).
 *
 * Port32: the asm kept a locked row block in ds and passed rows and
 * cells in registers; here a row block is its memory handle (locked by
 * VMLock, dereferenced again after anything that may move it: an LMem
 * block grows by moving), a row the chunk handle in it, a cell the
 * offset of its ColumnArrayElement in the row's chunk.
 */
#ifndef CELL_INT_H
#define CELL_INT_H

#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <vm.h>
#include <dbase.h>
#include <ec.h>
#include <cell.h>
#include "cellConstants.h"
#include "cellMacros.h"

/* cellRow.c */
MemHandle CellLockRowBlock(CellFunctionParameters *cfp, word row);
MemHandle CellForceLockRowBlock(CellFunctionParameters *cfp, word row);
ChunkHandle CellGetRowPointer(MemHandle mh, word row);
ChunkHandle CellForceGetRowPointer(MemHandle mh, word row);
byte *CellRowPtr(MemHandle mh, ChunkHandle row);
word CellRowSize(MemHandle mh, ChunkHandle row);
word CellFindCellInRow(MemHandle mh, ChunkHandle row, byte column,
		       Boolean *found);
word CellForceFindCellInRow(MemHandle mh, ChunkHandle row, byte column,
			    VMFileHandle file);
void CellRowDeleteCell(CellFunctionParameters *cfp, word row, byte column);
Boolean CellZeroRow(CellFunctionParameters *cfp, MemHandle mh,
		    ChunkHandle ch, word row);
void CellCreateRowBlock(CellFunctionParameters *cfp, word row);
ChunkHandle CellCreateEmptyRow(MemHandle mh, word row);
void CellFreeRowBlock(CellFunctionParameters *cfp, MemHandle mh, word row);
void CellUnlockAndDirtyRowBlock(MemHandle mh);
void CellUnlockRowBlock(MemHandle mh);

/* cellCell.c */
Boolean CellCheckCellDBItem(CellFunctionParameters *cfp, word row,
			    byte column, DBGroup *group, DBItem *item);

/* cellRange.c */
RangeEnumFlags CellRangeEnumCall(RangeEnumParams *rep, word row,
				 word column, void **cell, Boolean *abort,
				 RangeEnumFlags flags);
Boolean CellRangeEnumLockCell(CellFunctionParameters *cfp,
			      RangeEnumParams *rep, word row, word column,
			      RangeEnumFlags flags, void **cell);
void CellRangeEnumUnlockCell(RangeEnumParams *rep, RangeEnumFlags flags,
			     Boolean exists, void *cell);

/* cellFlags.c */
Boolean CellRangeEnumRowFlags(CellFunctionParameters *cfp,
			      RangeEnumParams *rep, RangeEnumFlags flags);

/* cellUtils.c */
void CellUnlockAndDirtyRowBlockWithHandle(MemHandle *mh);
word CellComputeRowRangeSize(MemHandle mh, ChunkHandle row, byte start,
			     byte end, word *entries);
void CellCopyRowRange(MemHandle smh, ChunkHandle srow, MemHandle dmh,
		      ChunkHandle drow, byte start, byte end);
Boolean CellDeleteRowRange(MemHandle mh, ChunkHandle row, byte start,
			   byte end);
Boolean CellEnsureSourceBlock(InsertRowParams *irp, RangeInsertParams *rip);
void CellUnlockDestBlock(InsertRowParams *irp);
void CellUnlockSourceBlock(InsertRowParams *irp);
void CellComputeNextSourceAndDestRBStarts(InsertRowParams *irp,
					  RangeInsertParams *rip);

/* cellSort.c */
word CellFindNextCellInRow(MemHandle mh, ChunkHandle row, byte column);

/* cellEC.c */
#if ERROR_CHECK
void CellECCheckRow(word row);
void CellECCheckCellParams(const CellFunctionParameters *cfp);
void CellECCheckRowOrder(MemHandle mh, ChunkHandle row);
void CellECCheckRange(const Rectangle *r);
#else
#define CellECCheckRow(row)		((void) 0)
#define CellECCheckCellParams(cfp)	((void) 0)
#define CellECCheckRowOrder(mh, row)	((void) 0)
#define CellECCheckRange(r)		((void) 0)
#endif

#endif
