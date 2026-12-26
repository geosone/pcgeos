/*
 * vmstoreCode.c, vmstoreInit.c, vmstoreC.asm -- after vmstoreCode.asm,
 * vmstoreInit.asm, vmstoreC.asm: the VM files that hold the bodies of
 * messages.  A name array in a block of the admin file lists them (name,
 * the handle if the file is open, the VMStatus of its open, the count of
 * users, the used and free blocks and the size at the last close);
 * MailboxGetVMFile hands out a file that has room for the number of
 * blocks the caller expects (a new one if none has), MailboxDoneWithVMFile
 * gives it back, and the last user closes it (and deletes it if it holds
 * nothing but its map).
 *
 * The C stubs of vmstoreC.asm are these functions: the asm's carry and ax
 * are the result and *vmStatus.
 */
#include "mailboxInt.h"
#include <Ansi/string.h>
#include <system.h>

#define EA_FREE_ELEMENT	((sbyte) 0xff)

/* the data of an element; the name (with its null) follows */
typedef struct GEOS_PACKED {
    VMFileHandle	VMSE_handle;	/* file handle, if open */
    word		VMSE_vmStatus;	/* VMStatus of the original VMOpen */
    word		VMSE_refCount;	/* number of things that have the file */
    word		VMSE_usedBlocks;	/* used blocks in the header */
    word		VMSE_freeBlocks;	/* free blocks in the header */
    dword		VMSE_fileSize;	/* the size, after VMUpdate */
} VMStoreEntry;

/* the whole element: the element array's reference header, the data, the name */
typedef struct GEOS_PACKED {
    NameArrayElement	VMSE_meta;
    VMStoreEntry	VMSE_data;
} VMStoreElement;

#define VMSE_NAME(e)	((char *) (e) + sizeof(VMStoreElement))

static Boolean IsFree(const VMStoreElement *e)
{
    return e->VMSE_meta.NAE_meta.REH_refCount.WAAH_high == EA_FREE_ELEMENT;
}

#define VMS_OPEN_FLAGS	(VMAF_USE_BLOCK_LEVEL_SYNCHRONIZATION | \
			 VMAF_ALLOW_SHARED_MEMORY | VMAF_FORCE_DENY_WRITE)

/*
 * VMStoreInit: a new store (vmStore = 0: a name array in a block of the
 * admin file) or an old one (its elements say no file is open: a new
 * session).  Returns the VM block handle.
 */
word VMStoreInit(word vmStore)
{
    VMFileHandle file = MailboxGetAdminFile();
    MemHandle mh;
    LMemBlockHeader *h;
    optr arr;
    word i, n;

    if (!vmStore) {
	ChunkHandle ch;

	vmStore = VMAllocLMem(file, LMEM_TYPE_GENERAL, 0);
	VMModifyUserID(file, vmStore, MBVMID_VM_STORE);
	h = VMLock(file, vmStore, &mh);
	ch = NameArrayCreate(mh, sizeof(VMStoreEntry), 0, 0);
	EC_ERROR_IF(ch != h->LMBH_offset, VM_STORE_MAP_NOT_FIRST_CHUNK);
	VMDirty(mh);
	VMUnlock(mh);
	return vmStore;
    }
    h = VMLock(file, vmStore, &mh);
    arr = ConstructOptr(mh, h->LMBH_offset);
    n = ChunkArrayGetCount(arr);
    for (i = 0; i < n; i++) {
	VMStoreElement *e = ChunkArrayElementToPtr(arr, i, NULL);

	if (IsFree(e))
	    continue;
	e->VMSE_data.VMSE_refCount = 0;
	e->VMSE_data.VMSE_handle = 0;
    }
    VMDirty(mh);
    VMUnlock(mh);
    return vmStore;
}

/* VMSLock: the VM store's name array, locked (*mh); the array's optr */
static optr VMSLock(MemHandle *mh)
{
    VMFileHandle file = MailboxGetAdminFile();
    word store = AdminGetVMStore();
    LMemBlockHeader *h;
#if ERROR_CHECK
    VMInfoStruct info;

    EC_ERROR_IF(!VMInfo(file, store, &info) || info.userId != MBVMID_VM_STORE,
		VM_STORE_HANDLE_INVALID);
#endif
    h = VMLock(file, store, mh);
    return ConstructOptr(*mh, h->LMBH_offset);
}

/* VMSUnlock: dirty if asked, unlock */
static void VMSUnlock(MemHandle mh, Boolean dirty)
{
    if (dirty)
	VMDirty(mh);
    VMUnlock(mh);
}

/* ---------------------------------------------------------------------
 * Closing, opening
 * ------------------------------------------------------------------- */

/* VMSClose: the used blocks, the free blocks and the size are stored */
static void VMSClose(VMStoreElement *e)
{
    VMHeaderInfoStruct info;
    VMFileHandle f = e->VMSE_data.VMSE_handle;

    VMGetHeaderInfo(f, &info);
    e->VMSE_data.VMSE_usedBlocks = info.usedBlocks;
    e->VMSE_data.VMSE_freeBlocks = info.freeBlocks;
    VMUpdate(f);
    e->VMSE_data.VMSE_fileSize = FileSize(f);
    VMClose(f, TRUE);
    e->VMSE_data.VMSE_handle = 0;
}

/* the state of the search of MailboxGetVMFile */
typedef struct {
    word	numBlocks;
    VMFileHandle found;
} GetFileData;

/*
 * VMSGetVMFileCallback: an entry that has room for the blocks.  TRUE:
 * found (d->found).  An entry whose file cannot be opened is ignored; a
 * bad VM file is deleted and made again.
 */
static Boolean VMSGetVMFileCallback(void *element, void *enumData)
{
    VMStoreElement *e = element;
    GetFileData *d = enumData;
    VMHeaderInfoStruct info;
    dword total;
    VMFileHandle f;
    word status;

    if (IsFree(e))
	return FALSE;
    if (e->VMSE_data.VMSE_handle) {
	VMGetHeaderInfo(e->VMSE_data.VMSE_handle, &info);
	total = info.usedBlocks;
    } else
	total = e->VMSE_data.VMSE_usedBlocks;
    total += d->numBlocks;
    if (total > 0xffff || total > VMS_MAX_HANDLES)
	return FALSE;
    e->VMSE_data.VMSE_refCount++;
    if (e->VMSE_data.VMSE_handle) {
	d->found = e->VMSE_data.VMSE_handle;
	return TRUE;
    }
    MailboxPushToMailboxDir();
    f = VMOpen(VMSE_NAME(e), VMS_OPEN_FLAGS, VMO_OPEN, 0);
    status = (word) ThreadGetError();
    if (!f) {
	EC_WARNING(UNABLE_TO_OPEN_EXISTING_VMSTORE_FILE);
	if (status == VM_OPEN_INVALID_VM_FILE) {
	    FileDelete(VMSE_NAME(e));
	    f = VMOpen(VMSE_NAME(e), VMS_OPEN_FLAGS, VMO_CREATE, 0);
	    status = (word) ThreadGetError();
	}
    }
    FilePopDir();
    if (!f) {
	e->VMSE_data.VMSE_refCount--;
	return FALSE;
    }
    e->VMSE_data.VMSE_handle = f;
    e->VMSE_data.VMSE_vmStatus = status;
    d->found = f;
    return TRUE;
}

/*
 * VMSCreateFilename: the template with the number of the element that
 * the next add will take (the first free one, else the count) for \1.
 */
static void VMSCreateFilename(optr arr, char *filename)
{
    static const char tmpl[] = MAILBOX_MESSAGES_NAME_TEMPLATE;
    ElementArrayHeader *h = LMemDeref(arr);
    word num = h->EAH_freePtr;
    const char *s;
    char *d = filename;

    if (num == EA_FREE_LIST_TERMINATOR)
	num = h->EAH_meta.CAH_count;
    for (s = tmpl; *s; s++) {
	if (*s == '\1') {
	    char digits[UHTA_NULL_TERM_BUFFER_SIZE];

	    UtilHex32ToAscii(digits, num, UHTAF_SBCS_STRING | UHTAF_NULL_TERMINATE);
	    strcpy(d, digits);
	    d += strlen(digits);
	} else
	    *d++ = *s;
    }
    *d = '\0';
}

/*
 * VMSCreateNewFile: a new file for the store (a bad file of that name is
 * deleted); the element is added with one user.  0: could not (*status).
 */
static VMFileHandle VMSCreateNewFile(optr arr, word *status)
{
    char filename[FILE_LONGNAME_BUFFER_SIZE];
    VMStoreEntry data;
    VMFileHandle f;

    VMSCreateFilename(arr, filename);
    MailboxPushToMailboxDir();
    for (;;) {
	f = VMOpen(filename, VMS_OPEN_FLAGS, VMO_CREATE_TRUNCATE, 0);
	*status = (word) ThreadGetError();
	if (f)
	    break;
	if (*status != VM_OPEN_INVALID_VM_FILE) {
	    EC_WARNING(UNABLE_TO_CREATE_VMSTORE_FILE);
	    break;
	}
	if (FileDelete(filename)) {
	    EC_WARNING(UNABLE_TO_DELETE_EXISTING_BAD_VMSTORE_FILE);
	    break;
	}
    }
    FilePopDir();
    if (!f)
	return 0;
    memset(&data, 0, sizeof(data));
    data.VMSE_handle = f;
    data.VMSE_vmStatus = *status;
    data.VMSE_refCount = 1;
    NameArrayAdd(arr, filename, (word) (strlen(filename) + 1),
		 NAAF_SET_DATA_ON_REPLACE, &data);
    return f;
}

/*
 * MailboxGetVMFile: a VM file with room for `expectedNumBlocks' more
 * blocks (0: VMS_DEFAULT_NUM_BLOCKS); 0 with *vmStatus on error.
 */
VMFileHandle MailboxGetVMFile(word expectedNumBlocks, word *vmStatus)
{
    MemHandle mh;
    optr arr = VMSLock(&mh);
    GetFileData d;

    d.numBlocks = expectedNumBlocks ? expectedNumBlocks
				    : VMS_DEFAULT_NUM_BLOCKS;
    d.found = 0;
    if (!ChunkArrayEnum(arr, &d, VMSGetVMFileCallback))
	d.found = VMSCreateNewFile(arr, vmStatus);
    VMSUnlock(mh, TRUE);
    UtilUpdateAdminFile();
    return d.found;
}

typedef struct {
    VMFileHandle	file;
    word		element;
    char		*name;
} FindFileData;

/* VMSFindFileCallback: the entry of a file handle */
static Boolean VMSFindFileCallback(void *element, void *enumData)
{
    VMStoreElement *e = element;
    FindFileData *d = enumData;

    if (IsFree(e) || e->VMSE_data.VMSE_handle != d->file)
	return FALSE;
    if (d->name)
	strcpy(d->name, VMSE_NAME(e));
    return TRUE;
}

/* MailboxGetVMFileName: the name of a file that the store opened */
void MailboxGetVMFileName(VMFileHandle file, FileLongName *namep)
{
    MemHandle mh;
    char *name = (char *) namep;
    optr arr = VMSLock(&mh);
    FindFileData d;

    d.file = file;
    d.name = name;
    EC_ERROR_IF(!ChunkArrayEnum(arr, &d, VMSFindFileCallback),
		ASKED_FOR_NAME_OF_VM_FILE_NOT_OPENED_BY_US);
    VMSUnlock(mh, FALSE);
}

/*
 * MailboxDoneWithVMFile: one user less; the last one closes the file, and
 * a file with nothing in it but its map goes (the element too).
 */
void MailboxDoneWithVMFile(VMFileHandle file)
{
    MemHandle mh;
    optr arr = VMSLock(&mh);
    FindFileData d;
    word i, n = ChunkArrayGetCount(arr);
    VMStoreElement *e = NULL;

    d.file = file;
    d.name = NULL;
    for (i = 0; i < n; i++) {
	e = ChunkArrayElementToPtr(arr, i, NULL);
	if (VMSFindFileCallback(e, &d))
	    break;
	e = NULL;
    }
    EC_ERROR_IF(!e, DONE_WITH_VM_FILE_NOT_OPENED_BY_US);
    if (e && !--e->VMSE_data.VMSE_refCount) {
	VMSClose(e);
	if (e->VMSE_data.VMSE_usedBlocks == 1) {
	    char name[FILE_LONGNAME_BUFFER_SIZE];
	    word token;

	    strcpy(name, VMSE_NAME(e));
	    MailboxPushToMailboxDir();
	    if (FileDelete(name))
		EC_WARNING(UNABLE_TO_DELETE_EMPTY_VMSTORE_FILE);
	    FilePopDir();
	    token = NameArrayFind(arr, name, (word) (strlen(name) + 1), NULL);
	    ElementArrayDelete(arr, token);
	}
    }
    VMSUnlock(mh, TRUE);
    UtilUpdateAdminFile();
}

/*
 * MailboxOpenVMFile: the file of the name that the store knows (opened
 * again if nobody has it now); 0 with *vmStatus on error
 * (VM_FILE_NOT_FOUND: not in the store).
 */
VMFileHandle MailboxOpenVMFile(FileLongName *namep, word *vmStatus)
{
    MemHandle mh;
    const char *name = (const char *) namep;
    optr arr = VMSLock(&mh);
    word token, size;
    VMStoreElement *e;
    VMFileHandle f;
    Boolean dirty = FALSE;

    token = NameArrayFind(arr, name, (word) (strlen(name) + 1), NULL);
    if (token == CA_NULL_ELEMENT) {
	EC_WARNING(OPEN_VM_FILE_NOT_OPENED_BY_US);
	*vmStatus = VM_FILE_NOT_FOUND;
	VMSUnlock(mh, FALSE);
	return 0;
    }
    e = ChunkArrayElementToPtr(arr, token, &size);
    if (e->VMSE_data.VMSE_refCount) {
	e->VMSE_data.VMSE_refCount++;
	*vmStatus = e->VMSE_data.VMSE_vmStatus;
	f = e->VMSE_data.VMSE_handle;
	VMSUnlock(mh, TRUE);
	return f;
    }
    MailboxPushToMailboxDir();
    f = VMOpen(VMSE_NAME(e), VMS_OPEN_FLAGS, VMO_OPEN, 0);
    *vmStatus = (word) ThreadGetError();
    FilePopDir();
    if (f) {
	e->VMSE_data.VMSE_handle = f;
	e->VMSE_data.VMSE_vmStatus = *vmStatus;
	e->VMSE_data.VMSE_refCount = 1;
	dirty = TRUE;
    }
    VMSUnlock(mh, dirty);
    return f;
}

/* VMStoreExit: every file still open is closed (a missing "done with") */
void VMStoreExit(void)
{
    MemHandle mh;
    optr arr = VMSLock(&mh);
    word i, n = ChunkArrayGetCount(arr);

    for (i = 0; i < n; i++) {
	VMStoreElement *e = ChunkArrayElementToPtr(arr, i, NULL);

	if (IsFree(e) || !e->VMSE_data.VMSE_refCount)
	    continue;
	EC_WARNING(MISSING_CALL_TO_MailboxDoneWithVMFile);
	e->VMSE_data.VMSE_refCount = 0;
	VMSClose(e);
    }
    VMSUnlock(mh, TRUE);
}
