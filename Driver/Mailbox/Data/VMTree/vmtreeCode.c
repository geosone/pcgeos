/*
 * vmtreeCode.c -- after vmtreeCode.asm: storing, deleting and fetching the
 * body, its size and its integrity.
 */
#include "vmtreeInt.h"

static VMChain GetChain(const void *ref)
{
    VMChain c;

    memcpy(&c, ref, sizeof(c));
    return c;
}

/*
 * VMTCreateSafeCopyOfTree: a copy of the chain in a file of the library
 */
static MailboxError CopyTree(VMFileHandle file, VMChain chain,
			     VMFileHandle *newFile, VMChain *newChain)
{
    word blocks, items, status;
    dword size;
    VMFileHandle dest;

    if (!VMInfoVMChain(file, chain, &size, &blocks, &items))
	return ME_CANNOT_CREATE_MESSAGE_FILE;
    dest = MailboxGetVMFile(blocks + items, &status);
    if (!dest)
	return ME_CANNOT_CREATE_MESSAGE_FILE;
    *newChain = VMCopyVMChain(file, chain, dest);
    *newFile = dest;
    return ME_SUCCESS;
}

/* the mbox-ref: the chunk is resized to chain and name; the size */
static word CreateMboxRef(optr mboxRef, VMFileHandle file, VMChain chain)
{
    FileLongName name;
    word size;
    byte *ref;

    MailboxGetVMFileName(file, &name);
    size = (word) (VMTMR_CHAIN_SIZE + strlen((char *) name) + 1);
    LMemReAlloc(mboxRef, size);
    ref = LMemDeref(mboxRef);
    memcpy(ref, &chain, sizeof(chain));
    strcpy((char *) ref + VMTMR_CHAIN_SIZE, (char *) name);
    return size;
}

/* VMTreeStoreBody (DR_MBDD_STORE_BODY): volatile data is copied */
Boolean VMTreeStoreBody(DriverRegs *r)
{
    MBDDBodyRefs *refs = r->DR_farPtr;
    const VMTreeAppRef *app = refs->MBDDBR_appRef;
    VMFileHandle file = app->VMTAR_vmFile;
    VMChain chain = app->VMTAR_vmChain;
    Boolean volatileData = (refs->MBDDBR_flags & MMF_BODY_DATA_VOLATILE) != 0;

    if (volatileData) {
	MailboxError e = CopyTree(app->VMTAR_vmFile, app->VMTAR_vmChain,
				  &file, &chain);

	if (e) {
	    r->DR_ax = e;
	    return TRUE;
	}
    }
    refs->MBDDBR_mboxRefLen = CreateMboxRef(refs->MBDDBR_mboxRef, file,
					    chain);
    if (volatileData)
	MailboxDoneWithVMFile(file);
    return FALSE;
}

/* VMTreeDeleteBody (DR_MBDD_DELETE_BODY): the chain goes from its file */
Boolean VMTreeDeleteBody(DriverRegs *r)
{
    const byte *ref = r->DR_farPtr;
    FileLongName name;
    word status;
    VMFileHandle file;

    strcpy((char *) name, VMTMR_FILENAME(ref));
    file = MailboxOpenVMFile(&name, &status);
    if (!file) {
	r->DR_ax = ME_CANNOT_OPEN_MESSAGE_FILE;
	return TRUE;
    }
    VMFreeVMChain(file, GetChain(ref));
    VMUpdate(file);
    MailboxDoneWithVMFile(file);
    return FALSE;
}

/* VMTreeDeleteBodyAppRef (DR_MBDD_DONE_WITH_BODY_AND_DELETE) */
Boolean VMTreeDeleteBodyAppRef(DriverRegs *r)
{
    const VMTreeAppRef *app = r->DR_farPtr;

    VMFreeVMChain(app->VMTAR_vmFile, app->VMTAR_vmChain);
    MailboxDoneWithVMFile(app->VMTAR_vmFile);
    return FALSE;
}

/*
 * VMTOpenAndValidate: the file of the mbox-ref, open, and its chain; a
 * chain that is not all there is an invalid body
 */
static VMFileHandle OpenAndValidate(const byte *ref, VMChain *chain,
				    MailboxError *error)
{
    FileLongName name;
    word status;
    VMFileHandle file;

    strcpy((char *) name, VMTMR_FILENAME(ref));
    file = MailboxOpenVMFile(&name, &status);
    if (!file) {
	*error = ME_CANNOT_OPEN_MESSAGE_FILE;
	return 0;
    }
    *chain = GetChain(ref);
    if (!VMInfoVMChain(file, *chain, NULL, NULL, NULL)) {
	MailboxDoneWithVMFile(file);
	*error = ME_MESSAGE_BODY_INVALID;
	return 0;
    }
    return file;
}

/*
 * VMTreeGetBody (DR_MBDD_GET_BODY, DR_MBDD_STEAL_BODY): the app-ref has the
 * chain and the open file (DR_MBDD_DONE_WITH_BODY lets it go)
 */
Boolean VMTreeGetBody(DriverRegs *r)
{
    MBDDBodyRefs *refs = r->DR_farPtr;
    VMTreeAppRef *app = refs->MBDDBR_appRef;
    VMChain chain;
    MailboxError e = ME_SUCCESS;
    VMFileHandle file = OpenAndValidate(refs->MBDDBR_mboxPtr, &chain, &e);

    if (!file) {
	r->DR_ax = e;
	return TRUE;
    }
    if (refs->MBDDBR_appRefLen < sizeof(VMTreeAppRef)) {
	MailboxDoneWithVMFile(file);
	r->DR_ax = ME_APP_REF_BUF_TOO_SMALL;
	return TRUE;
    }
    app->VMTAR_vmChain = chain;
    app->VMTAR_vmFile = file;
    refs->MBDDBR_appRefLen = sizeof(VMTreeAppRef);
    return FALSE;
}

/* VMTreeDoneWithBody (DR_MBDD_DONE_WITH_BODY; DR_farPtr = the app-ref) */
Boolean VMTreeDoneWithBody(DriverRegs *r)
{
    const VMTreeAppRef *app = r->DR_farPtr;

    MailboxDoneWithVMFile(app->VMTAR_vmFile);
    return FALSE;
}

/* VMTreeBodySize (DR_MBDD_BODY_SIZE): DR_ax = the bytes of all blocks */
Boolean VMTreeBodySize(DriverRegs *r)
{
    const byte *ref = r->DR_farPtr;
    FileLongName name;
    word status;
    VMFileHandle file;
    dword size;
    Boolean ok;

    strcpy((char *) name, VMTMR_FILENAME(ref));
    file = MailboxOpenVMFile(&name, &status);
    if (!file) {
	r->DR_ax = ME_CANNOT_OPEN_MESSAGE_FILE;
	return TRUE;
    }
    ok = VMInfoVMChain(file, GetChain(ref), &size, NULL, NULL);
    MailboxDoneWithVMFile(file);
    if (!ok) {
	r->DR_ax = ME_MESSAGE_BODY_INVALID;
	return TRUE;
    }
    r->DR_ax = size;
    return FALSE;
}

/* VMTreeCheckIntegrity (DR_MBDD_CHECK_INTEGRITY): TRUE if the body is not */
Boolean VMTreeCheckIntegrity(DriverRegs *r)
{
    VMChain chain;
    MailboxError e;
    VMFileHandle file = OpenAndValidate(r->DR_farPtr, &chain, &e);

    if (!file)
	return TRUE;
    MailboxDoneWithVMFile(file);
    return FALSE;
}
