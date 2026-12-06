/*
 * cellMacros.h -- after cellMacros.def: where a row is, in the list of
 * row blocks and in its row block.
 */
#ifndef CELL_MACROS_H
#define CELL_MACROS_H

#include "cellConstants.h"

/* the index of the row block of `row' in CFP_rowBlocks */
#define ComputeRowBlockIndex(row) \
    (CellECCheckRow(row), (word) ((row) >> ROW_TO_ROW_BLOCK_SHIFT_COUNT))

/* the index of `row' in its row block */
#define ComputeRowChunkIndex(row) \
    (CellECCheckRow(row), (word) ((row) & ROW_TO_ROW_CHUNK_MASK))

/*
 * The chunk of `row' in its row block (at `b'): the row blocks hold
 * N_ROWS_PER_ROW_BLOCK handles right after the header, a row each
 * (the asm: size LMemBlockHeader + 2 * index; Port32: from LMBH_offset,
 * where the handles are in memory).
 */
#define ComputeRowChunkHandle(b, row) \
    ((ChunkHandle) (((LMemBlockHeader *) (b))->LMBH_offset + \
		    2 * ComputeRowChunkIndex(row)))

/* the first row of the next row block */
#define ComputeNextRowBlockStart(row) \
    (CellECCheckRow(row), \
     (word) (((row) + N_ROWS_PER_ROW_BLOCK) & ~ROW_TO_ROW_CHUNK_MASK))

#endif
