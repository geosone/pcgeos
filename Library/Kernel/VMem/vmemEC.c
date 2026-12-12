/*
 * vmemEC.c -- after vmemEC.asm: the checks of VM files, VM blocks and
 * their memory handles that geodes call (ECVMCheckVMFile,
 * ECVMCheckVMBlockHandle, ECVMCheckMemHandle).
 *
 * Port32: the file is checked by its handle (a VM file, else
 * VM_BAD_FILE_HANDLE), a block by its entry in the header (in use, else
 * VM_BAD_BLOCK_HANDLE), a memory handle by the VM block it holds (else
 * VM_NOT_A_VM_BLOCK); the asm's walk of the header's lists
 * (VMCheckStrucs) is the header's own business here: it is read and
 * written whole (vmemHeader.c).  There is no VM file override.
 */
#include "kernelC.h"
#include "vmemInt.h"

void ECVMCheckMemHandle(MemHandle mh)
{
    (void) VMMemBlockToVMBlock(mh, NULL);
}

void ECVMCheckVMFile(VMFileHandle file)
{
    (void) VMFileOf(file);
}

void ECVMCheckVMBlockHandle(VMFileHandle file, VMBlockHandle block)
{
    VMCheckBlock(VMFileOf(file), block);
}
