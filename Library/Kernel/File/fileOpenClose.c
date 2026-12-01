/*
 * fileOpenClose.c -- opening, creating and closing files (after
 * fileOpenClose.asm).
 *
 * A file handle is a SIG_FILE handle owned by the process of the thread
 * that opened it (a VM file's SIG_VM handle stands for its file, FileOf); its HE_addr is the KFile with what the file system
 * driver of its disk keeps (DR_FS_ALLOC_OP, DR_FS_HANDLE_OP).
 * FileDuplicateHandle gives another handle to the same KFile, so both
 * share the position as with DOS.  The files a geode still has open are
 * closed when it is freed.
 *
 * Not yet: the deny modes (sharing), temporary files, open/close
 * notification.
 */
#include "kernelC.h"

#include <string.h>

KFile *FileOf(FileHandle fh)
{
    HandleEntry *he = HandleEntryOf(fh);

    /* a VM file's handle stands for its file, as in DOS16, where it was
     * the file handle (the TrueType driver asks its cache file's
     * protocol so) */
    if (he->HE_type == SIG_VM && ((KVMFile *) he->HE_addr)->VF_file)
	he = HandleEntryOf(((KVMFile *) he->HE_addr)->VF_file);
    if (he->HE_type != SIG_FILE)
	KernelFatal(ILLEGAL_HANDLE);
    return he->HE_addr;
}

static FileHandle NewHandle(KFile *kf, byte access)
{
    FileHandle fh = HandleAlloc(SIG_FILE, GeodeGetProcessHandle());

    if (!fh) {
	KernelSetError(ERROR_TOO_MANY_OPEN_FILES);
	return 0;
    }
    HandleEntryOf(fh)->HE_addr = kf;
    HandleEntryOf(fh)->HE_flags = access;
    kf->KF_refs++;
    return fh;
}

typedef struct {
    word	O_flags;
    FileAttrs	O_attrs;
    Boolean	O_create;
    KFile	*O_kf;
    Boolean	O_new;		/* the create made the file */
    char	O_dp[FILE_DISK_PATH_SIZE];
} OpenOp;

static word OpenAt(FSDDisk *d, const char *dp, void *data)
{
    OpenOp *o = data;
    FileAttrs a;
    word e;

    o->O_kf->KF_file.FF_disk = d;
    if (!o->O_create)
	e = FSD_OF(d)->FSD_open(d, dp, o->O_flags, &o->O_kf->KF_file);
    else {
	o->O_new = FSD_OF(d)->FSD_getAttrs(d, dp, &a) != 0;
	e = FSD_OF(d)->FSD_create(d, dp, o->O_flags, o->O_attrs,
				  &o->O_kf->KF_file);
    }
    if (!e && strlen(dp) < sizeof(o->O_dp))
	strcpy(o->O_dp, dp);
    return e;
}

/* open or create (create: FileCreate's flags) the file at `name', at
 * the first place of the path that has it (or its directory), or at
 * dp on disk if that is given */
static FileHandle OpenOn(FSDDisk *disk, const char *dp, const char *name,
			 word flags, FileAttrs attrs, Boolean create)
{
    KFile *kf;
    FSDDisk *d;
    FileHandle fh;
    OpenOp o;
    word e;

    kf = ghal_mem_alloc(sizeof(KFile), GHAL_MEM_ZERO);
    if (!kf) {
	KernelSetError(ERROR_INSUFFICIENT_MEMORY);
	return 0;
    }
    o.O_flags = flags;
    o.O_attrs = attrs;
    o.O_create = create;
    o.O_kf = kf;
    o.O_new = FALSE;
    o.O_dp[0] = 0;
    e = disk ? OpenAt(disk, dp, &o) : FileOpOnPath(name, OpenAt, &o);
    if (e) {
	ghal_mem_free(kf);
	KernelSetError(e);
	return 0;
    }
    d = kf->KF_file.FF_disk;
    fh = NewHandle(kf, (byte) (flags & FCF_ACCESS));
    if (!fh) {
	FSD_OF(d)->FSD_close(&kf->KF_file);
	ghal_mem_free(kf);
	return 0;
    }
    d->FDK_inUse++;
    if (o.O_new)
	FileNotifyCreate(d, o.O_dp);
    else if (create && (flags & FCF_MODE) == FILE_CREATE_TRUNCATE)
	FileNotify(FCNT_CONTENTS, d, FileIDOfOpen(&kf->KF_file));
    if (FSDCheckOpenCloseNotifyEnabled())
	FileNotify(FCNT_OPEN, d, FileIDOfOpen(&kf->KF_file));
    KernelSetError(0);
    return fh;
}

static FileHandle Open(const char *name, word flags, FileAttrs attrs,
		       Boolean create)
{
    return OpenOn(NULL, NULL, name, flags, attrs, create);
}

/* create (open: it is there) at a place found */
static FileHandle OpenIn(FSDDisk *disk, const char *dp, word flags,
			 FileAttrs attrs)
{
    return OpenOn(disk, dp, NULL, flags, attrs, TRUE);
}

FileHandle FileOpen(const char *name, FileAccessFlags flags)
{
    return Open(name, flags, 0, FALSE);
}

/* the first place of the path that has the file */
typedef struct {
    FSDDisk	*F_disk;
    char	F_dp[FILE_DISK_PATH_SIZE];
} FindOp;

static word FindAt(FSDDisk *d, const char *dp, void *data)
{
    FindOp *f = data;
    FileAttrs a;
    word e = FSD_OF(d)->FSD_getAttrs(d, dp, &a);

    if (e)
	return e;
    if (strlen(dp) >= sizeof(f->F_dp))
	return ERROR_PATH_TOO_LONG;
    f->F_disk = d;
    strcpy(f->F_dp, dp);
    return 0;
}

/*
 * Without FCF_NATIVE a GEOS file (the driver: with the GeosFileHeader).
 * In a standard path spread over several directories the file is
 * created in the first one whose directory exists, and
 * FILE_CREATE_TRUNCATE and FILE_CREATE_ONLY look for an existing file
 * only there: one of the same name in a later (shared, read-only)
 * directory does not count.  FILE_CREATE_NO_TRUNCATE opens an existing
 * file in any of them (fileOpenClose.asm, FileCreate).
 */
FileHandle FileCreate(const char *name, FileCreateFlags flags,
		      FileAttrs attributes)
{
    FindOp f;

    if ((flags & FCF_MODE) != FILE_CREATE_TRUNCATE &&
	(flags & FCF_MODE) != FILE_CREATE_NO_TRUNCATE &&
	(flags & FCF_MODE) != FILE_CREATE_ONLY) {
	KernelSetError(ERROR_ARGS_INVALID);
	return 0;
    }
    if ((flags & FCF_MODE) == FILE_CREATE_NO_TRUNCATE) {
	f.F_disk = NULL;
	if (!FileOpOnPath(name, FindAt, &f) && f.F_disk)
	    return OpenIn(f.F_disk, f.F_dp, flags, attributes);
    }
    return Open(name, flags, attributes, TRUE);
}

FileHandle FileDuplicateHandle(FileHandle fh)
{
    FileHandle nh = NewHandle(FileOf(fh), HandleEntryOf(fh)->HE_flags);

    if (nh)
	KernelSetError(0);
    return nh;
}

static word Close(FileHandle fh)
{
    KFile *kf = FileOf(fh);
    word e = 0;

    HandleFree(fh);
    if (--kf->KF_refs == 0) {
	FSDDisk *d = kf->KF_file.FF_disk;
	Boolean notify = kf->KF_written || FSDCheckOpenCloseNotifyEnabled();
	FileID id = notify ? FileIDOfOpen(&kf->KF_file) : 0;

	FileUnlockAll(kf);
	e = FSD_OF(d)->FSD_close(&kf->KF_file);
	d->FDK_inUse--;
	if (kf->KF_written)
	    FileNotify(FCNT_CONTENTS, d, id);
	if (FSDCheckOpenCloseNotifyEnabled())
	    FileNotify(FCNT_CLOSE, d, id);
	ghal_mem_free(kf);
    }
    return e;
}

word FileClose(FileHandle fh, Boolean noErrorFlag)
{
    word e = Close(fh);

    if (e && noErrorFlag)
	KernelFatal(FILE_ERROR_NOT_EXPECTED);
    KernelSetError(e);
    return e;
}

void FileFreeHandle(FileHandle fh)
{
    Close(fh);
}

/* FileCreateTempFile: a new file in `dir' (a buffer with room for 14
 * more characters, which get the name) named by eight hex digits, the
 * timer count XOR'd with the process handle, and ".TMP"; the next number
 * while one exists.  flags: FileCreateFlags (FCF_NATIVE) and the access
 * (fileOpenClose.asm). */
FileHandle FileCreateTempFile(const char *dir, FileCreateFlags flags,
			      FileAttrs attributes)
{
    static const char hex[] = "0123456789ABCDEF";
    char *path = (char *) dir, *name;
    dword count;
    FileHandle fh;
    int i;

    name = path + strlen(path);
    if (name != path && name[-1] != '\\')
	*name++ = '\\';
    count = TimerGetCount() ^ ((dword) GeodeGetProcessHandle() << 16);
    flags = (FileCreateFlags) ((flags & ~FCF_MODE) | FILE_CREATE_ONLY);
    for (;;) {
	for (i = 0; i < 8; i++)
	    name[i] = hex[(count >> (28 - 4 * i)) & 15];
	strcpy(name + 8, ".TMP");
	fh = FileCreate(path, flags, attributes);
	if (fh || ThreadGetError() != ERROR_FILE_EXISTS)
	    return fh;
	count++;
    }
}

void FileEnableOpenCloseNotification(void)
{
    ghal_crit_enter();
    openCloseNotificationCount++;
    ghal_crit_leave();
}

void FileDisableOpenCloseNotification(void)
{
    ghal_crit_enter();
    if (openCloseNotificationCount)
	openCloseNotificationCount--;
    ghal_crit_leave();
}
