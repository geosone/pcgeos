/*
 * cellConstants.h -- after cellConstants.def: the constants of the cell
 * library, its fatal errors (enum FatalErrors, numbered from 0 in the
 * order of the .def file) and the frame of the row insertion.
 */
#ifndef CELL_CONSTANTS_H
#define CELL_CONSTANTS_H

#include <geos.h>
#include <cell.h>

#define DEFAULT_CELL_SIZE		30	/* size of a new cell */
#define ROW_BLOCK_ID			0x0506	/* VM user ID of a row block */
#define INITIAL_ROW_BLOCK_FREE_SPACE	258

/* the handle table entry of a chunk without data: an empty row (the
 * asm's -1, the kernel's LMEM_NOMEM_HANDLE) */
#define EMPTY_ROW_CHUNK			0xffff

/* (cell.def, which cell.h does not have) */
#define ROW_TO_ROW_BLOCK_SHIFT_COUNT	5
#define ROW_TO_ROW_CHUNK_MASK		0x1f

/*
 * A row is a chunk of its row block: a ColumnArrayHeader and the cells
 * of the row by column, each a ColumnArrayElement.  The element is the
 * DOS16 layout of the file, 5 bytes without padding: the column, then
 * the DB item (group, item), so the fields are read as bytes.
 */
#define CAE_SIZE		5
#define CAE_COLUMN(e)		(((byte *) (e))[0])

/* the words of an element, unaligned (in the file as in memory) */
static inline word CellGetWord(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static inline void CellPutWord(byte *p, word w)
{
    p[0] = (byte) w;
    p[1] = (byte) (w >> 8);
}

#define CAE_GROUP(e)		CellGetWord((const byte *) (e) + 1)
#define CAE_ITEM(e)		CellGetWord((const byte *) (e) + 3)
#define CAE_SET_GROUP(e, g)	CellPutWord((byte *) (e) + 1, (g))
#define CAE_SET_ITEM(e, i)	CellPutWord((byte *) (e) + 3, (i))

enum {
    CELL_CANNOT_FREE_NON_EMPTY_ARRAY,
    CELL_PASSED_SEGMENT_HAS_NO_HANDLE,
    CELL_PASSED_SEGMENT_IN_UNLOCKED_BLOCK,
    CELL_PASSED_OFFSET_PAST_END_OF_BLOCK,
    CELL_PASSED_SIZE_IS_TOO_LARGE,
    CELL_PASSED_DB_ITEM_HAS_BAD_GROUP,
    CELL_PASSED_RANGE_HAS_UNORDERED_ROWS,
    CELL_PASSED_RANGE_HAS_UNORDERED_COLUMNS,
    SPARSE_ARRAY_ELEMENTS_ARE_NOT_ORDERED,
    ROW_BLOCK_MUST_EXIST,
    ROW_MUST_EXIST,
    CELL_MUST_EXIST,
    ROW_IS_OUT_OF_BOUNDS,
    ONLY_SPECIAL_CALLBACKS_CAN_FREE_CELLS,
    ROW_ELEMENTS_ARE_NOT_ORDERED,
    RANGE_ENUM_NESTED_TOO_DEEPLY,
    RANGE_ENUM_FLAGS_ARE_SCREWED,
    NO_FREEING_ALLOWED_NOW,
    THERE_MUST_BE_SOME_DATA_TO_SWAP,
    SOME_KEY_IS_ALREADY_LOCKED,
    THERE_IS_NO_LOCKED_KEY,
    ROW_AND_ROW_BLOCK_MUST_EXIST,
    CELL_ALREADY_EXISTED_BEFORE,
    CELL_PASSED_BAD_PARAMS,
    CELL_PASSED_BAD_FILE,
    RANGE_ENUM_PARAMS_MUST_BE_ON_STACK,
    MUST_PASS_REF_ROW_FLAGS_TO_RETURN_REF_ROW_FLAGS_MODIFIED
};

/*
 * InsertRowParams: the state of InsertRowCommon.  The asm kept the
 * handles of the locked row blocks; here the memory handles.
 */
typedef struct _InsertRowParams InsertRowParams;
struct _InsertRowParams {
    word	IRP_source;		/* current row */
    word	IRP_dest;		/* destination row */
    word	IRP_end;		/* place to stop */
    sword	IRP_increment;		/* +1 or -1 */
    MemHandle	IRP_sourceBlock;	/* source row block (locked) */
    MemHandle	IRP_destBlock;		/* destination row block (locked) */
    word	IRP_nextSource;		/* start of the next source block */
    word	IRP_nextDest;		/* start of the next dest block */
    void	(*IRP_callback)(InsertRowParams *irp, RangeInsertParams *rip,
				ChunkHandle row);
};

#endif
