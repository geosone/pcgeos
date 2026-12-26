/*
 * vmtreeRead.c -- after vmtreeRead.asm: the reading of the chain for a
 * transmission.  Each call gives the next block: the data of a block of
 * the chain (the user id is the extra word), the data of a DB item behind a
 * tree header with a count of -1.  The stack holds what is to come: a
 * chain pushes its next block, a tree its children (the first on top).
 */
#include "vmtreeInt.h"

/*
 * VMTreeReadInitialize (DR_MBDD_READ_INITIALIZE; DR_farPtr = the mbox-ref):
 * DR_si = the token, DR_bx = the number of blocks (VM blocks and DB items),
 * DR_cx = the bytes
 */
Boolean VMTreeReadInitialize(DriverRegs *r)
{
    const byte *ref = r->DR_farPtr;
    FileLongName name;
    word status, blocks, items;
    VMFileHandle file;
    VMChain chain;
    dword size;
    MemHandle token;
    VMTreeReadState *s;

    strcpy((char *) name, VMTMR_FILENAME(ref));
    file = MailboxOpenVMFile(&name, &status);
    if (!file) {
	r->DR_ax = ME_CANNOT_OPEN_MESSAGE_FILE;
	return TRUE;
    }
    memcpy(&chain, ref, sizeof(chain));
    if (!VMInfoVMChain(file, chain, &size, &blocks, &items)) {
	MailboxDoneWithVMFile(file);
	r->DR_ax = ME_MESSAGE_BODY_INVALID;
	return TRUE;
    }
    token = VMTStateAlloc(sizeof(VMTreeReadState));
    if (!token) {
	MailboxDoneWithVMFile(file);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    s = VMTStateLock(token);
    s->VMTRS_vmFile = file;
    if (!VMTSInit(&s->VMTRS_stack) || !VMTSPush(&s->VMTRS_stack, chain)) {
	VMTSFree(&s->VMTRS_stack);
	VMTStateFree(token);
	MailboxDoneWithVMFile(file);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    r->DR_si = token;
    r->DR_bx = blocks + items;
    r->DR_cx = size;
    return FALSE;
}

/* the data of a VM block, in a block of memory (the caller frees it) */
static MemHandle CopyBlock(VMFileHandle file, VMBlockHandle block,
			   word *size)
{
    VMInfoStruct info;
    MemHandle mh, block_mh;
    const void *data;

    if (!VMInfo(file, block, &info))
	return 0;
    block_mh = MemAlloc(info.size ? info.size : 1, HF_DYNAMIC | HF_SHARABLE,
			HAF_LOCK);
    if (!block_mh)
	return 0;
    data = VMLock(file, block, &mh);
    memcpy(MemDeref(block_mh), data, info.size);
    VMUnlock(mh);
    MemUnlock(block_mh);
    *size = info.size;
    return block_mh;
}

/* the data of a DB item behind the header of a tree with the count -1 */
static MemHandle CopyDBItem(VMFileHandle file, DBGroupAndItem id, word *size)
{
    const void *item = DBLock(file, DBGroupFromGroupAndItem(id),
			      DBItemFromGroupAndItem(id));
    word len = LMemGetChunkSizePtr(item);
    MemHandle mh = MemAlloc(len + sizeof(VMChainTree),
			    HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
    VMChainTree *t;

    if (!mh) {
	DBUnlock((void *) item);
	return 0;
    }
    t = MemDeref(mh);
    t->VMCT_meta.VMC_next = VM_CHAIN_TREE;
    t->VMCT_offset = sizeof(VMChainTree);
    t->VMCT_count = (word) -1;
    memcpy(t + 1, item, len);
    DBUnlock((void *) item);
    MemUnlock(mh);
    *size = len + sizeof(VMChainTree);
    return mh;
}

/* the children of the tree block, the first one on top; none is null */
static Boolean PushChildren(VMTStack *stack, const byte *block)
{
    const VMChainTree *t = (const VMChainTree *) block;
    word i;

    for (i = t->VMCT_count; i > 0; i--) {
	dword child;

	memcpy(&child, block + t->VMCT_offset + (i - 1) * sizeof(dword),
	       sizeof(child));
	if (child && !VMTSPush(stack, child))
	    return FALSE;
    }
    return TRUE;
}

/*
 * VMTreeReadNextBlock (DR_MBDD_READ_NEXT_BLOCK; DR_si = the token): DR_bx =
 * the block (0 when the chain is through), DR_cx its bytes, DR_dx its user id
 */
Boolean VMTreeReadNextBlock(DriverRegs *r)
{
    VMTreeReadState *s = VMTStateLock(r->DR_si);
    VMFileHandle file = s->VMTRS_vmFile;
    dword at;
    MemHandle mh, out;
    const byte *data;
    VMBlockHandle next;
    word size, userId = 0;

    if (!VMTSPop(&s->VMTRS_stack, &at)) {
	r->DR_bx = r->DR_cx = r->DR_dx = 0;
	return FALSE;
    }
    if (DBItemFromGroupAndItem(at)) {
	out = CopyDBItem(file, at, &size);
    } else {
	VMBlockHandle block = (VMBlockHandle) (at >> 16);
	VMInfoStruct info;

	data = VMLock(file, block, &mh);
	memcpy(&next, data, sizeof(next));
	if (VMInfo(file, block, &info))
	    userId = info.userId;
	if (next == VM_CHAIN_TREE) {
	    if (!PushChildren(&s->VMTRS_stack, data))
		next = 0, userId = 0, data = NULL;
	} else if (next) {
	    if (!VMTSPush(&s->VMTRS_stack, (dword) next << 16))
		data = NULL;
	}
	VMUnlock(mh);
	out = data ? CopyBlock(file, block, &size) : 0;
    }
    if (!out) {
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    r->DR_bx = out;
    r->DR_cx = size;
    r->DR_dx = userId;
    return FALSE;
}

/* VMTreeReadComplete (DR_MBDD_READ_COMPLETE; DR_si = the token) */
Boolean VMTreeReadComplete(DriverRegs *r)
{
    VMTreeReadState *s = VMTStateLock(r->DR_si);

    MailboxDoneWithVMFile(s->VMTRS_vmFile);
    VMTSFree(&s->VMTRS_stack);
    VMTStateFree(r->DR_si);
    return FALSE;
}
