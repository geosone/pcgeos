/***********************************************************************
 * convertVMUtils.c -- convertVMUtils.asm in C: the used blocks of a VM
 * file listed, and the blocks of such a list freed.
 *
 * The asm walked the block table of the header itself; the kernel's VM
 * calls tell the same: VMGetHeaderInfo the end of the table, VMInfo
 * whether an entry is a used block (VMBT_USED or VMBT_DUP).
 ***********************************************************************/
#include "convertInt.h"
#include <heap.h>

/* VMHeader.VMH_blockTable and the size of a VMBlockHandle: the header's
 * own entry comes first and is never stored */
#define VMH_BLOCK_TABLE		32
#define VMBH_SIZE		12

/***********************************************************************
 *		ConvertGetVMBlockList
 ***********************************************************************
 * The used blocks of file (not its header) in a new block of
 * VMBlockHandles ending in 0.
 */
MemHandle _pascal _export ConvertGetVMBlockList(VMFileHandle file)
{
    VMHeaderInfoStruct info;
    MemHandle mh;
    VMBlockHandle *list, b;

    /* (marks the header dirty so it will not go away) */
    VMSetAttributes(file, 0, 0);
    VMGetHeaderInfo(file, &info);
    /* the count has the header, which leaves room for the 0 */
    mh = MemAlloc(info.usedBlocks * sizeof(VMBlockHandle), HF_DYNAMIC,
		  HAF_STANDARD_LOCK | HAF_NO_ERR);
    list = MemDeref(mh);
    for (b = VMH_BLOCK_TABLE + VMBH_SIZE; b < info.headerSize; b += VMBH_SIZE)
	if (VMInfo(file, b, NULL))
	    *list++ = b;
    *list = 0;
    MemUnlock(mh);
    return mh;
}

/***********************************************************************
 *		ConvertDeleteViaBlockList
 ***********************************************************************
 * The blocks of the list freed, and the list.
 */
void _pascal _export ConvertDeleteViaBlockList(VMFileHandle file,
					       MemHandle list)
{
    VMBlockHandle *b = MemLock(list);

    while (*b)
	VMFree(file, *b++);
    MemFree(list);
}
