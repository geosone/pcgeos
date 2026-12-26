/*
 * vmtreeUtils.c -- after vmtreeUtils.asm: the state of a read or a write is
 * a block of its own, kept locked; its handle is the token.  (The
 * information on a chain, VMTGetVMTreeInfo, is the kernel's
 * VMInfoVMChain.)
 */
#include "vmtreeInt.h"

MemHandle VMTStateAlloc(word size)
{
    return MemAlloc(size, HF_DYNAMIC, HAF_LOCK | HAF_ZERO_INIT);
}

void *VMTStateLock(MemHandle token)
{
    return MemDeref(token);
}

void VMTStateFree(MemHandle token)
{
    MemFree(token);
}
