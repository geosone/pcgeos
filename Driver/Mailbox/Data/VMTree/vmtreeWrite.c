/*
 * vmtreeWrite.c -- after vmtreeWrite.asm: the writing of a chain received.
 * The blocks come in the order the reading sent them: each fills the place
 * the stack says (the link of the head, the next link of a chain, the slot
 * of a child of a tree); a block of a chain or a tree makes places for what
 * follows.  The head of the chain is held in a block of its own until the
 * chain is through.
 */
#include "vmtreeInt.h"

/*
 * VMTreeWriteInitialize (DR_MBDD_WRITE_INITIALIZE; DR_bx = the number of
 * blocks): a file of the library, the block that holds the head, DR_si
 * the token
 */
Boolean VMTreeWriteInitialize(DriverRegs *r)
{
    MemHandle token = VMTStateAlloc(sizeof(VMTreeWriteState));
    VMTreeWriteState *s;
    word status;

    if (!token) {
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    s = VMTStateLock(token);
    s->VMTWS_vmFile = MailboxGetVMFile((word) r->DR_bx, &status);
    if (!s->VMTWS_vmFile) {
	VMTStateFree(token);
	r->DR_ax = ME_CANNOT_CREATE_MESSAGE_FILE;
	return TRUE;
    }
    s->VMTWS_holdHeadBlock = VMAlloc(s->VMTWS_vmFile, VMTDB_SIZE,
				     VMTREE_VM_USER_ID);
    if (!VMTSInit(&s->VMTWS_stack) ||
	!VMTSPush(&s->VMTWS_stack,
		  ((dword) s->VMTWS_holdHeadBlock << 16) | VMTDB_vmChain)) {
	VMTSFree(&s->VMTWS_stack);
	VMFree(s->VMTWS_vmFile, s->VMTWS_holdHeadBlock);
	MailboxDoneWithVMFile(s->VMTWS_vmFile);
	VMTStateFree(token);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    r->DR_si = token;
    return FALSE;
}

/*
 * LinkBlock: the next place of the stack gets the block (high word) and
 * the item (low word), or, at offset 0, a chain's next link: the block alone
 */
static void LinkBlock(VMTreeWriteState *s, VMBlockHandle block, DBItem item)
{
    dword at;
    MemHandle mh;
    byte *p;
    VMBlockHandle where;
    word offset;

    if (!VMTSPop(&s->VMTWS_stack, &at))
	return;
    where = (VMBlockHandle) (at >> 16);
    offset = (word) at;
    p = VMLock(s->VMTWS_vmFile, where, &mh);
    if (offset) {
	dword link = ((dword) block << 16) | item;

	memcpy(p + offset, &link, sizeof(link));
    } else {
	memcpy(p, &block, sizeof(block));
    }
    VMDirty(mh);
    VMUnlock(mh);
}

/* AddBlock: the memory block becomes a VM block of the file, linked */
static VMBlockHandle AddBlock(VMTreeWriteState *s, MemHandle data,
			      word userId)
{
    VMBlockHandle vb = VMAttach(s->VMTWS_vmFile, 0, data);

    VMModifyUserID(s->VMTWS_vmFile, vb, userId);
    LinkBlock(s, vb, 0);
    return vb;
}

/* AddDBItem: the data behind the tree header are a new item, linked */
static void AddDBItem(VMTreeWriteState *s, const byte *block, word size)
{
    word len = size - sizeof(VMChainTree);
    DBGroupAndItem id = DBRawAlloc(s->VMTWS_vmFile, DB_UNGROUPED, len);
    void *item = DBLockUngrouped(s->VMTWS_vmFile, id);

    memcpy(item, block + sizeof(VMChainTree), len);
    DBDirty(item);
    DBUnlock(item);
    LinkBlock(s, DBGroupFromGroupAndItem(id), DBItemFromGroupAndItem(id));
}

/* a tree: the slots of the children, each with a child, wait for them
 * (the first on top); the slots of the new block are cleared */
static void PushTreeSlots(VMTreeWriteState *s, VMBlockHandle vb)
{
    MemHandle mh;
    byte *p = VMLock(s->VMTWS_vmFile, vb, &mh);
    VMChainTree *t = (VMChainTree *) p;
    word i;

    for (i = t->VMCT_count; i > 0; i--) {
	word off = t->VMCT_offset + (i - 1) * sizeof(dword);
	dword child;

	memcpy(&child, p + off, sizeof(child));
	if (child) {
	    VMTSPush(&s->VMTWS_stack, ((dword) vb << 16) | off);
	    memset(p + off, 0, sizeof(child));
	}
    }
    VMDirty(mh);
    VMUnlock(mh);
}

/*
 * VMTreeWriteNextBlock (DR_MBDD_WRITE_NEXT_BLOCK; DR_si = the token, DR_bx
 * the block, DR_cx its bytes, DR_dx its user id): DR_ax 0 if the block was
 * taken (it belongs to the file now), 1 if the caller frees it (a DB item)
 */
Boolean VMTreeWriteNextBlock(DriverRegs *r)
{
    VMTreeWriteState *s = VMTStateLock(r->DR_si);
    MemHandle data = (MemHandle) r->DR_bx;
    word size = (word) r->DR_cx;
    byte *b = MemLock(data);
    VMBlockHandle next;
    word count = 0;
    Boolean isTree;

    memcpy(&next, b, sizeof(next));
    isTree = next == VM_CHAIN_TREE;
    if (isTree)
	memcpy(&count, b + offsetof(VMChainTree, VMCT_count), sizeof(count));
    if (isTree && count == (word) -1) {
	AddDBItem(s, b, size);
	MemUnlock(data);
	r->DR_ax = 1;
	return FALSE;
    }
    if (!isTree && next) {
	/* a chain: the next link is filled when the next block comes */
	word zero = 0;

	memcpy(b, &zero, sizeof(zero));
    }
    MemUnlock(data);
    {
	VMBlockHandle vb = AddBlock(s, data, (word) r->DR_dx);

	if (isTree)
	    PushTreeSlots(s, vb);
	else if (next)
	    VMTSPush(&s->VMTWS_stack, (dword) vb << 16);
    }
    r->DR_ax = 0;
    return FALSE;
}

/*
 * FixupHugeArrays: a huge array in the chain has the handles of the
 * blocks of the sender; they are put right (the directory block says what
 * is one)
 */
static void FixupHugeArrays(VMFileHandle file, VMBlockHandle block)
{
    while (block) {
	VMInfoStruct info;
	MemHandle mh;
	const byte *p;
	VMBlockHandle next;

	if (!VMInfo(file, block, &info))
	    return;
	if (info.userId == SVMID_HA_DIR_ID) {
	    VMHugeArrayFixup(file, block);
	    return;
	}
	p = VMLock(file, block, &mh);
	memcpy(&next, p, sizeof(next));
	if (next == VM_CHAIN_TREE) {
	    const VMChainTree *t = (const VMChainTree *) p;
	    word i;

	    for (i = 0; i < t->VMCT_count; i++) {
		dword child;

		memcpy(&child, p + t->VMCT_offset + i * sizeof(dword),
		       sizeof(child));
		if (!DBItemFromGroupAndItem(child) && (child >> 16))
		    FixupHugeArrays(file, (VMBlockHandle) (child >> 16));
	    }
	    next = 0;
	}
	VMUnlock(mh);
	block = next;
    }
}

/* the head of the chain, and the block that held it gone */
static VMChain TakeHead(VMTreeWriteState *s)
{
    MemHandle mh;
    const byte *p = VMLock(s->VMTWS_vmFile, s->VMTWS_holdHeadBlock, &mh);
    VMChain head;

    memcpy(&head, p + VMTDB_vmChain, sizeof(head));
    VMUnlock(mh);
    VMFree(s->VMTWS_vmFile, s->VMTWS_holdHeadBlock);
    return head;
}

/*
 * VMTreeWriteComplete (DR_MBDD_WRITE_COMPLETE; DR_si = the token, DR_farPtr
 * = the app-ref): the file is updated; a stack that is not empty means
 * blocks were missing
 */
Boolean VMTreeWriteComplete(DriverRegs *r)
{
    MemHandle token = r->DR_si;
    VMTreeWriteState *s = VMTStateLock(token);
    VMTreeAppRef *app = r->DR_farPtr;
    VMChain head = TakeHead(s);
    VMFileHandle file = s->VMTWS_vmFile;
    Boolean mismatched = s->VMTWS_stack.VMTS_count != 0;

    VMTSFree(&s->VMTWS_stack);
    VMTStateFree(token);
    if (mismatched) {
	VMFreeVMChain(file, head);
	MailboxDoneWithVMFile(file);
	r->DR_ax = ME_MESSAGE_BLOCKS_ARE_MISMATCHED;
	return TRUE;
    }
    if (!DBItemFromGroupAndItem(head))
	FixupHugeArrays(file, (VMBlockHandle) (head >> 16));
    app->VMTAR_vmChain = head;
    app->VMTAR_vmFile = file;
    if (VMUpdate(file)) {
	r->DR_ax = ME_CANNOT_SAVE_MESSAGE_FILE;
	return TRUE;
    }
    return FALSE;
}

/* VMTreeWriteCancel (DR_MBDD_WRITE_CANCEL; DR_si = the token): what came goes */
Boolean VMTreeWriteCancel(DriverRegs *r)
{
    MemHandle token = r->DR_si;
    VMTreeWriteState *s = VMTStateLock(token);
    VMChain head = TakeHead(s);

    VMFreeVMChain(s->VMTWS_vmFile, head);
    MailboxDoneWithVMFile(s->VMTWS_vmFile);
    VMTSFree(&s->VMTWS_stack);
    VMTStateFree(token);
    return FALSE;
}
