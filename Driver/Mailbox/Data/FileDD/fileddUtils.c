/*
 * fileddUtils.c -- after fileddUtils.asm: the files of the driver.  The
 * file of a body is named by its disk and its path from the root of the
 * disk.  The state of a read or a write is a block of its own (the
 * handle is the token the transport driver gets).
 */
#include "fileddInt.h"

/*
 * FDDCreateInMailboxDir: a new file in the library's directory; path
 * (room for a PathName) gets the path of it from the root of its disk,
 * *disk the disk.  The file is open for the writing, with `flags'.
 * The thread's directory is as it was.
 */
FileHandle FDDCreateInMailboxDir(char *path, FileCreateFlags flags,
				 FileAttrs attrs, DiskHandle *disk)
{
    char *p = path;
    FileHandle fh;

    MailboxPushToMailboxDir();
    *disk = FileConstructFullPath(&p, sizeof(PathName) - 16, 0, "", FALSE);
    if (!*disk) {
	FilePopDir();
	return 0;
    }
    fh = FileCreateTempFile(path, flags, attrs);
    FilePopDir();
    return fh;
}

/* FDDFileDelete: a file that is not there is deleted as well; the error */
word FDDFileDelete(DiskHandle disk, const char *path)
{
    word e;

    FilePushDir();
    if (!FileSetCurrentPath(disk, "\\")) {
	e = ThreadGetError();
	FilePopDir();
	return e ? e : ERROR_PATH_NOT_FOUND;
    }
    e = FileDelete(path);
    FilePopDir();
    return e == ERROR_FILE_NOT_FOUND ? 0 : e;
}

/*
 * FDDFileOpenWithDiskData: the file of a mbox-ref, its disk found again
 * (DiskRestore, with no question to the user); 0 if it cannot be opened.
 */
FileHandle FDDFileOpenWithDiskData(const FileDDMboxRef *ref,
				   FileAccessFlags flags)
{
    DiskHandle disk;
    FileHandle fh = 0;

    disk = DiskRestore((byte *) ref + ref->FMR_diskDataOffset, NULL);
    if (!disk)
	return 0;
    FilePushDir();
    if (FileSetCurrentPath(disk, "\\"))
	fh = FileOpen(FMR_FILENAME(ref), flags);
    FilePopDir();
    return fh;
}

/*
 * FDDFileSetExtAttributes: the attributes of the wire block (`count' of
 * them) to the file; the file is the thread's directory's ... of the disk.
 * The error.
 */
word FDDFileSetExtAttributes(DiskHandle disk, const char *path,
			     MemHandle block, word count)
{
    const byte *b;
    FileExtAttrDesc *d;
    const FileDDWireAttr *w;
    word i, e;

    d = malloc(count * sizeof(FileExtAttrDesc));
    if (!d)
	return ERROR_INSUFFICIENT_MEMORY;
    b = MemLock(block);
    w = (const FileDDWireAttr *) b;
    for (i = 0; i < count; i++) {
	d[i].FEAD_attr = (FileExtendedAttribute) w[i].WEA_attr;
	d[i].FEAD_value = (void *) (b + w[i].WEA_valueOffset);
	d[i].FEAD_size = w[i].WEA_size;
	d[i].FEAD_name = w[i].WEA_nameOffset ?
			 (char *) (b + w[i].WEA_nameOffset) : NULL;
    }
    FilePushDir();
    if (FileSetCurrentPath(disk, "\\"))
	e = FileSetPathExtAttributes(path, FEA_MULTIPLE, d, count);
    else
	e = ThreadGetError();
    FilePopDir();
    MemUnlock(block);
    free(d);
    return e;
}

/* the state blocks: kept locked, the token is the handle */
MemHandle FDDStateAlloc(word size)
{
    MemHandle mh = MemAlloc(size, HF_DYNAMIC, HAF_LOCK | HAF_ZERO_INIT);

    return mh;
}

void *FDDStateLock(MemHandle token)
{
    return MemDeref(token);
}

void FDDStateFree(MemHandle token)
{
    MemFree(token);
}
