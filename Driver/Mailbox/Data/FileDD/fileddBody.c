/*
 * fileddBody.c -- after fileddBody.asm: the storing and the deleting of a
 * body, the app-ref of it, its size and its integrity.
 */
#include "fileddInt.h"

/*
 * FDDResizeMboxRef: the chunk of the mbox-ref holds `nameLen' bytes of the
 * file's name and the saved disk; the size of the disk data is returned
 * (0: the disk cannot be saved)
 */
static word DiskDataSize(DiskHandle disk)
{
    word size = 0;

    DiskSave(disk, NULL, &size);
    return size;
}

/*
 * FDDGenerateMboxRef: the reference of the library to the file of the
 * app-ref `appRef': the chunk `mboxRef' is resized, filled in; the size
 * of it.  0 and the error if it cannot be made.
 */
static MailboxError GenerateMboxRef(const FileDDAppRef *appRef, word flags,
				    optr mboxRef, word *newSize)
{
    const char *name = (const char *) appRef + sizeof(DiskHandle);
    word nameLen = (word) strlen(name) + 1;
    word diskSize = DiskDataSize(appRef->FAR_diskHandle);
    word total = sizeof(FileDDMboxRef) + nameLen + diskSize;
    FileDDMboxRef *ref;
    byte *diskData;
    word size;

    if (!diskSize)
	return ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
    LMemReAlloc(mboxRef, total);
    ref = LMemDeref(mboxRef);
    ref->FMR_deleteAfterTransmit =
	flags & (MMF_DELETE_BODY_AFTER_TRANSMISSION | MMF_BODY_DATA_VOLATILE);
    ref->FMR_filenameLen = nameLen;
    ref->FMR_diskDataOffset = sizeof(FileDDMboxRef) + nameLen;
    ref->FMR_diskDataLen = diskSize;
    memcpy((byte *) ref + sizeof(FileDDMboxRef), name, nameLen);
    diskData = (byte *) ref + ref->FMR_diskDataOffset;
    size = diskSize;
    if (!DiskSave(appRef->FAR_diskHandle, diskData, &size))
	return ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
    *newSize = total;
    return ME_SUCCESS;
}

/*
 * CopyToMailboxDir: a volatile body is copied into a new file of the
 * library's directory; `newRef' is its app-ref.
 */
static MailboxError CopyToMailboxDir(const FileDDAppRef *appRef,
				     FileDDMaxAppRef *newRef)
{
    FileHandle fh;
    DiskHandle disk;
    const char *name = (const char *) appRef + sizeof(DiskHandle);

    fh = FDDCreateInMailboxDir(newRef->FMAR_filename,
			       (FileCreateFlags) (FILE_ACCESS_W | FILE_DENY_RW),
			       FILE_ATTR_NORMAL, &disk);
    if (!fh)
	return ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
    newRef->FMAR_diskHandle = disk;
    /* the copy needs a file that is not there */
    if (FileClose(fh, FALSE) ||
	FDDFileDelete(disk, newRef->FMAR_filename) ||
	FileCopy(name, newRef->FMAR_filename, appRef->FAR_diskHandle, disk))
	return ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
    return ME_SUCCESS;
}

/*
 * FileDDStoreBody (DR_MBDD_STORE_BODY): a body that is volatile is copied;
 * the library has the reference to the file.
 */
Boolean FileDDStoreBody(DriverRegs *r)
{
    MBDDBodyRefs *refs = r->DR_farPtr;
    const FileDDAppRef *appRef = refs->MBDDBR_appRef;
    FileDDMaxAppRef copy;
    MailboxError e;
    word size;

    copy.FMAR_filename[0] = 0;
    if (refs->MBDDBR_flags & MMF_BODY_DATA_VOLATILE) {
	e = CopyToMailboxDir(appRef, &copy);
	if (!e)
	    e = GenerateMboxRef((FileDDAppRef *) &copy, refs->MBDDBR_flags,
				refs->MBDDBR_mboxRef, &size);
	/* the copy is not wanted any more if it was not stored */
	if (e && copy.FMAR_filename[0])
	    FDDFileDelete(copy.FMAR_diskHandle, copy.FMAR_filename);
    } else {
	e = GenerateMboxRef(appRef, refs->MBDDBR_flags, refs->MBDDBR_mboxRef,
			    &size);
    }
    if (e) {
	r->DR_ax = e;
	return TRUE;
    }
    refs->MBDDBR_mboxRefLen = size;
    return FALSE;
}

/*
 * FileDDDeleteBody (DR_MBDD_DELETE_BODY): the file goes if the reference says
 * it is the library's (a copy, or to be deleted after the transmission).
 */
Boolean FileDDDeleteBody(DriverRegs *r)
{
    const FileDDMboxRef *ref = r->DR_farPtr;
    DiskHandle disk;

    if (!ref->FMR_deleteAfterTransmit)
	return TRUE;
    disk = DiskRestore((byte *) ref + ref->FMR_diskDataOffset, NULL);
    if (!disk)
	return TRUE;
    return FDDFileDelete(disk, FMR_FILENAME(ref)) != 0;
}

/*
 * FileDDGetBody (DR_MBDD_GET_BODY and DR_MBDD_STEAL_BODY: the same here, the
 * body is a file any way): the app-ref of the mbox-ref.
 */
Boolean FileDDGetBody(DriverRegs *r)
{
    MBDDBodyRefs *refs = r->DR_farPtr;
    const FileDDMboxRef *ref = refs->MBDDBR_mboxPtr;
    FileDDAppRef *app = refs->MBDDBR_appRef;
    DiskHandle disk;
    word need;

    if (FDDCheckIntegrityOf(ref)) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    need = sizeof(DiskHandle) + ref->FMR_filenameLen;
    if (refs->MBDDBR_appRefLen < need) {
	r->DR_ax = ME_APP_REF_BUF_TOO_SMALL;
	return TRUE;
    }
    disk = DiskRestore((byte *) ref + ref->FMR_diskDataOffset, NULL);
    if (!disk) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    app->FAR_diskHandle = disk;
    memcpy((byte *) app + sizeof(DiskHandle), FMR_FILENAME(ref),
	   ref->FMR_filenameLen);
    refs->MBDDBR_appRefLen = need;
    return FALSE;
}

/*
 * FileDDBodySize (DR_MBDD_BODY_SIZE): the size of the file; the header of a
 * GEOS file is part of the body (DR_ax gets the dword).
 */
Boolean FileDDBodySize(DriverRegs *r)
{
    const FileDDMboxRef *ref = r->DR_farPtr;
    FileHandle fh = FDDFileOpenWithDiskData(ref, (FileAccessFlags)
					    (FILE_DENY_W | FILE_ACCESS_R));
    dword size;
    GeosFileType type;

    if (!fh) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    size = FileSize(fh);
    if (!FileGetHandleExtAttributes(fh, FEA_FILE_TYPE, &type, sizeof(type)) &&
	type != GFT_NOT_GEOS_FILE)
	size += 256;
    FileClose(fh, FALSE);
    r->DR_ax = size;
    return FALSE;
}

/* FileDDDoneWithBodyAndDelete (DR_MBDD_DONE_WITH_BODY_AND_DELETE) */
Boolean FileDDDoneWithBodyAndDelete(DriverRegs *r)
{
    const FileDDAppRef *app = r->DR_farPtr;

    return FDDFileDelete(app->FAR_diskHandle,
			 (const char *) app + sizeof(DiskHandle)) != 0;
}

/* the body is intact if its file can be opened */
Boolean FDDCheckIntegrityOf(const FileDDMboxRef *ref)
{
    FileHandle fh = FDDFileOpenWithDiskData(ref, (FileAccessFlags)
					    (FILE_DENY_NONE | FILE_ACCESS_R));

    if (!fh)
	return TRUE;
    FileClose(fh, FALSE);
    return FALSE;
}

/* FileDDCheckIntegrity (DR_MBDD_CHECK_INTEGRITY): TRUE if the body is not */
Boolean FileDDCheckIntegrity(DriverRegs *r)
{
    return FDDCheckIntegrityOf(r->DR_farPtr);
}
