/***********************************************************************
 * convertManager.c -- convertManager.asm in C: the asm only includes
 * the other files.  Here the helpers of convertInt.h for 1.X data that
 * the asm had from the kernel: the chunks of a DOS16 LMem block by
 * their file handles, and the relocation of a DOS16 handle
 * (objectReloc.asm, vmemObject.asm VMObjIndexToMemHandle).
 ***********************************************************************/
#include "convertInt.h"
#include <object.h>

/* VMHeader.VMH_blockTable, size VMBlockHandle */
#define VMH_BLOCK_TABLE		32
#define VMBH_SIZE		12

/* ObjRelocationID: RID_SOURCE:4, RID_INDEX:12 */
#define RID_SOURCE(h)		((h) >> 12)
#define RID_INDEX(h)		((h) & 0x0fff)

byte *ConvertOldDeref(MemHandle mh, word fileChunk)
{
    optr o;

    if (!fileChunk)
	return NULL;
    o = ConstructOptr(mh, ConvertOldChunk(fileChunk));
    if (!LMemGetChunkSize(o))
	return NULL;
    return LMemDeref(o);
}

MemHandle ConvertOldRelocHandle(word h, MemHandle block, VMFileHandle file)
{
    switch (RID_SOURCE(h)) {
    case ORS_CURRENT_BLOCK:
	return block;
    case ORS_VM_HANDLE:
    case ORS_NON_STATE_VM:
	return VMVMBlockToMemBlock(file, (VMBlockHandle)
				   (RID_INDEX(h) * VMBH_SIZE + VMH_BLOCK_TABLE));
    default:
	return 0;
    }
}

VMBlockHandle ConvertOldRelocToVMBlock(word h)
{
    if (!h)
	return 0;
    return (VMBlockHandle) (RID_INDEX(h) * VMBH_SIZE + VMH_BLOCK_TABLE);
}
