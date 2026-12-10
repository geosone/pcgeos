/***********************************************************************
 * convertInt.h -- the internals of the convert library shared by its
 * files (after convertConstant.def and convertManager.asm).
 *
 * 1.X data in the port.  A converted 1.X file is a 2.0 VM file in the
 * DOS16 format (convertVM.c).  Its blocks are read by the kernel as on
 * DOS16: an LMem block (VMBF_LMEM, or a header that is one, ABI 13b)
 * gets the Port32 LMem layout, its chunks keep their DOS16 bytes, and
 * the chunk handles of the file are CONVERT_LMEM_DOS16_DELTA lower than
 * in memory.  Its object blocks are not relocated (ConvertVMFile clears
 * VMA_OBJECT_RELOC): the 1.X objects are DOS16 bytes, read with the
 * little-endian accessors below and the offsets of the .def files; a
 * chunk handle in them is a file one (ConvertOldDeref), a handle an
 * unrelocated DOS16 one (ConvertOldRelocHandle).
 ***********************************************************************/
#ifndef CONVERTINT_H
#define CONVERTINT_H

#include <geos.h>
#include <heap.h>
#include <lmem.h>
#include <vm.h>

/* the difference between the chunk handles of a DOS16 LMem block and
 * those in memory (Port32/ABI.md 13b) */
#define CONVERT_LMEM_DOS16_DELTA	((word) (sizeof(LMemBlockHeader) - 16))

/* little-endian fields of 1.X data */
static inline word CvtGet16(const void *p)
{
    const byte *b = p;
    return (word) (b[0] | (b[1] << 8));
}
static inline dword CvtGet32(const void *p)
{
    const byte *b = p;
    return (dword) CvtGet16(b) | ((dword) CvtGet16(b + 2) << 16);
}
static inline void CvtSet16(void *p, word v)
{
    byte *b = p;
    b[0] = (byte) v;
    b[1] = (byte) (v >> 8);
}
static inline void CvtSet32(void *p, dword v)
{
    CvtSet16(p, (word) v);
    CvtSet16((byte *) p + 2, (word) (v >> 16));
}

/* the memory chunk handle of a chunk handle of the file */
static inline ChunkHandle ConvertOldChunk(word fileChunk)
{
    return fileChunk ? (ChunkHandle) (fileChunk + CONVERT_LMEM_DOS16_DELTA)
		     : 0;
}

/* the data of chunk fileChunk (a file chunk handle) of the locked LMem
 * block mh; NULL for chunk 0 or an empty chunk */
byte *ConvertOldDeref(MemHandle mh, word fileChunk);

/* the memory handle of the unrelocated DOS16 handle h (an
 * ObjRelocationID) in the object block `block' of file: ORS_NON_STATE_VM
 * and ORS_VM_HANDLE a block of the file, ORS_CURRENT_BLOCK the block
 * itself; 0 if none (as ObjDoRelocation RELOC_HANDLE did) */
MemHandle ConvertOldRelocHandle(word h, MemHandle block, VMFileHandle file);

/* the VM block handle of the unrelocated DOS16 handle h of 1.X data,
 * as RelocToVMBlock (convertText.asm) computed it: its RID_INDEX taken
 * as an index in the block table, whatever its RID_SOURCE; 0 for 0 */
VMBlockHandle ConvertOldRelocToVMBlock(word h);

/* MSG_GEN_PROCESS_UNDO_IGNORE_ACTIONS / _ACCEPT_ACTIONS to the process
 * (convertDrawDocument.c) */
void DrawUndoIgnoreActions(void);
void DrawUndoAcceptActions(void);

/* the 1.X graphics string player (convertGString.goc): for each 1.X
 * opcode the routine that reads its data (PlayElemTable) and the kernel
 * routine it calls (KernRoutTable), both in convertGStringTables.goc */
typedef enum {
    PE_END_STRING, PE_COMMENT, PE_NO_ARGS, PE_ERROR, PE_ROTATE,
    PE_TRANS_SCALE, PE_TMATRIX, PE_TWO_COORDS, PE_ONE_COORD_TO,
    PE_DRAW_HALF_LINE, PE_ONE_COORD, PE_BITMAP, PE_DATA_PTR, PE_DATA_OPTR,
    PE_DRAW_CHAR, PE_DRAW_TEXT, PE_TEXT_FIELD, PE_POLY_COORD,
    PE_BYTE_ATTR, PE_3BYTE_ATTR, PE_LINE_WIDTH, PE_LINE_ATTR,
    PE_DWORD_ATTR, PE_LINE_STYLE, PE_AREA_ATTR, PE_WORD_ATTR,
    PE_SPACE_PAD, PE_TEXT_ATTR, PE_SET_FONT, PE_CUSTOM_MASK,
    PE_CUSTOM_STYLE, PE_CLIP_RECT
} GSPlayElemRout;

typedef enum {
    KR_END_GSTRING, KR_COMMENT, KR_NULL_OP, KR_ESCAPE, KR_SAVE_STATE,
    KR_RESTORE_STATE, KR_NEW_PAGE, KR_APPLY_ROTATION, KR_APPLY_SCALE,
    KR_APPLY_TRANSLATION, KR_SET_TRANSFORM, KR_APPLY_TRANSFORM,
    KR_SET_NULL_TRANSFORM, KR_DRAW_LINE, KR_DRAW_LINE_TO, KR_DRAW_RECT,
    KR_DRAW_RECT_TO, KR_DRAW_HLINE, KR_DRAW_HLINE_TO, KR_DRAW_VLINE,
    KR_DRAW_VLINE_TO, KR_DRAW_POINT, KR_DRAW_POINT_AT_CP, KR_DRAW_BITMAP,
    KR_DRAW_BITMAP_AT_CP, KR_DRAW_CHAR, KR_DRAW_CHAR_AT_CP, KR_DRAW_TEXT,
    KR_DRAW_TEXT_AT_CP, KR_DRAW_TEXT_FIELD, KR_DRAW_POLYLINE,
    KR_DRAW_ELLIPSE, KR_DRAW_SPLINE, KR_DRAW_POLYGON, KR_FILL_RECT,
    KR_FILL_RECT_TO, KR_FILL_POLYGON, KR_FILL_ELLIPSE, KR_SET_MIX_MODE,
    KR_REL_MOVE_TO, KR_MOVE_TO, KR_SET_LINE_COLOR, KR_SET_LINE_MASK,
    KR_SET_LINE_COLOR_MAP, KR_SET_LINE_WIDTH, KR_SET_LINE_JOIN,
    KR_SET_LINE_END, KR_SET_LINE_ATTR, KR_SET_MITER_LIMIT,
    KR_SET_LINE_STYLE, KR_SET_AREA_COLOR, KR_SET_AREA_MASK,
    KR_SET_AREA_COLOR_MAP, KR_SET_AREA_ATTR, KR_SET_TEXT_COLOR,
    KR_SET_TEXT_MASK, KR_SET_TEXT_COLOR_MAP, KR_SET_TEXT_STYLE,
    KR_SET_TEXT_MODE, KR_SET_TEXT_SPACE_PAD, KR_SET_TEXT_ATTR, KR_SET_FONT,
    KR_SET_GSTRING_BOUNDS, KR_CREATE_PALETTE, KR_DESTROY_PALETTE,
    KR_SET_PALETTE_ENTRY, KR_SET_PALETTE, KR_SET_TRACK_KERN,
    KR_INIT_DEFAULT_TRANSFORM, KR_SET_DEFAULT_TRANSFORM, KR_SET_CLIP_RECT,
    KR_SET_WIN_CLIP_RECT
} GSKernRout;

#define GS12X_NUM_OPCODES	90	/* 1.X opcodes 0..89 */
extern const byte PlayElemTable[GS12X_NUM_OPCODES];	/* GSPlayElemRout */
extern const byte KernRoutTable[GS12X_NUM_OPCODES];	/* GSKernRout */

#endif /* CONVERTINT_H */
