/*
 * vmtreeInt.h -- the VM Tree Data Driver in C (after vmtreeConstant.def;
 * Port32/ABI.md 13gm).
 *
 * The body of a message is a VM chain, a tree of VM blocks (and DB items)
 * in a file of the library (VMStore).  The reference of the library (the
 * mbox-ref) is the chain and the name of the file; the reference of the
 * application is the chain and the open file (CInclude/Mailbox/vmtree.h).
 *
 * A transmission sends the blocks one by one in the order of the chain:
 * a block of the data, its next block (a chain) or its children (a tree).
 * Each block comes with its user id (the extra word of the read and write
 * functions); a DB item comes as a tree block with a count of -1 and the
 * data of the item behind it.  The receiver links the blocks again; the
 * link words of a block are meaningless on the wire.
 */
#ifndef _VMTREEINT_H_
#define _VMTREEINT_H_

#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <vm.h>
#include <dbase.h>
#include <heap.h>
#include <lmem.h>
#include <string.h>
#include <stdlib.h>
#include <geosdriver.h>
#include "mailboxInt.h"
#include <Mailbox/vmtree.h>

#define VMTREE_VM_USER_ID		0xc1c1
#define DEFAULT_STACK_BLOCK_SIZE	1024

/* the reference of the library: the chain (a dword, so not aligned:
 * kept as bytes), the name of the file after it */
#define VMTMR_CHAIN_SIZE	4
#define VMTMR_FILENAME(ref)	((const char *) (ref) + VMTMR_CHAIN_SIZE)

/* the block that holds the head of the chain while it is received: the
 * link is at VMTDB_vmChain, not at the position of VMCL_next */
#define VMTDB_vmChain		2
#define VMTDB_SIZE		6

/* the stack of the places a transmission still has to do or fill: a
 * dword each (the high word a VM block, the low word an item or an offset) */
typedef struct {
    dword	*VMTS_elements;
    word	VMTS_count;
    word	VMTS_size;
} VMTStack;

typedef struct {
    VMFileHandle	VMTRS_vmFile;
    VMTStack		VMTRS_stack;
} VMTreeReadState;

typedef struct {
    VMFileHandle	VMTWS_vmFile;
    VMTStack		VMTWS_stack;
    VMBlockHandle	VMTWS_holdHeadBlock;
} VMTreeWriteState;

extern const MBDDInfo DriverTable;

/* vmtreeStack.c */
extern Boolean VMTSInit(VMTStack *s);
extern Boolean VMTSPush(VMTStack *s, dword element);
extern Boolean VMTSPop(VMTStack *s, dword *element);
extern void VMTSFree(VMTStack *s);

/* vmtreeUtils.c */
extern MemHandle VMTStateAlloc(word size);
extern void *VMTStateLock(MemHandle token);
extern void VMTStateFree(MemHandle token);

/* vmtreeCode.c */
extern Boolean VMTreeStoreBody(DriverRegs *r);
extern Boolean VMTreeDeleteBody(DriverRegs *r);
extern Boolean VMTreeDeleteBodyAppRef(DriverRegs *r);
extern Boolean VMTreeGetBody(DriverRegs *r);
extern Boolean VMTreeDoneWithBody(DriverRegs *r);
extern Boolean VMTreeBodySize(DriverRegs *r);
extern Boolean VMTreeCheckIntegrity(DriverRegs *r);

/* vmtreeRead.c */
extern Boolean VMTreeReadInitialize(DriverRegs *r);
extern Boolean VMTreeReadNextBlock(DriverRegs *r);
extern Boolean VMTreeReadComplete(DriverRegs *r);

/* vmtreeWrite.c */
extern Boolean VMTreeWriteInitialize(DriverRegs *r);
extern Boolean VMTreeWriteNextBlock(DriverRegs *r);
extern Boolean VMTreeWriteComplete(DriverRegs *r);
extern Boolean VMTreeWriteCancel(DriverRegs *r);

/* the kernel's routine that sets a received huge array right (the asm's
 * FixupHugeArrayChain) */
extern void VMHugeArrayFixup(VMFileHandle file, VMBlockHandle dir);

#endif
