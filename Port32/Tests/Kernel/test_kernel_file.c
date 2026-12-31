/*
 * test_kernel_file.c -- the file routines of the C kernel
 * (Library/Kernel/File: filePath.c, fileOpenClose.c, fileIO.c,
 * fileFile.c, FSD, Drive, Disk) on the HostFS driver, on every host.
 *
 * The GEOS top directory is GFTOP next to the program (on DOS the
 * program runs from a writable disk).  Checked: standard paths and
 * their directories, current paths (relative, absolute, "..", push and
 * pop, taken over by a new thread), create/open/read/write/seek/
 * truncate/size/close, duplicated handles sharing the position, date
 * and time, attributes, rename, copy and move, directories, drives
 * and disks (the
 * HostFS drive of the top directory, paths with a drive name), and the
 * error codes.
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"

#include <setjmp.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static jmp_buf catcher;
static KernelFatalError caught;

static void Catch(KernelFatalError code)
{
    caught = code;
    longjmp(catcher, 1);
}

static char top[260];

static const char *H(const char *rel)
{
    static char buf[4][300];
    static int n;
    char *b = buf[n++ & 3], *p;

    sprintf(b, "%s/%s", top, rel);
#ifdef GEOS_HOST_DOS32
    for (p = b; *p; p++)
	if (*p == '/')
	    *p = '\\';
#else
    (void) p;
#endif
    return b;
}

static void RemoveTree(const char *path)
{
    ghal_dir *d;
    ghal_fs_info info;
    char name[260], sub[400];

    if (ghal_fs_opendir(path, &d) == GHAL_OK) {
	while (ghal_fs_readdir(d, name, sizeof(name), &info) == GHAL_OK) {
	    sprintf(sub, "%s%c%s", path, HostFSSep(), name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(sub);
	    else {
		ghal_fs_set_attrs(sub, 0);
		ghal_fs_delete(sub);
	    }
	}
	ghal_fs_closedir(d);
    }
    ghal_fs_rmdir(path);
}

/* everything below the top (GEOS files have generated names on DOS) */
static void Cleanup(void)
{
    RemoveTree(top);
}

static SemaphoreHandle done;
static DiskHandle childDisk;
static char childPath[64];

static word Child(word v)
{
    (void) v;
    childDisk = FileGetCurrentPath(childPath, sizeof(childPath));
    ThreadVSem(done);
    return 0;
}

int main(int argc, char **argv)
{
    FileHandle f, g;
    char buf[64], *slash;
    dword base;
    FileDateAndTime fdat;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);	/* all of it, should DOS crash */
    kernelFatalHook = Catch;
    kernelCurrentGeode = 0x2340;
    strncpy(top, argv[0], sizeof(top) - 8);
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "GFTOP");
    else
	strcpy(top, "GFTOP");
    Cleanup();
    CHECK(ghal_fs_mkdir(top) == GHAL_OK);
    FileSetTopHostPath(top);
    KernelThreadInit(PRIORITY_STANDARD);
    base = HandleCountUsed();

    /* the first thread starts at the top */
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_TOP &&
	  buf[0] == 0);

    /* standard paths: the directories of DOS16 GEOS */
    CHECK(FileCreateDir("DOCUMENT") == 0);
    CHECK(FileCreateDir("\\SYSTEM") == 0);
    CHECK(FileCreateDir("SYSTEM\\FS") == 0);
    FileSetStandardPath(SP_FILE_SYSTEM_DRIVERS);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) ==
	  (DiskHandle) SP_FILE_SYSTEM_DRIVERS && buf[0] == 0);
    f = FileCreate("D.TXT", FCF_NATIVE | FILE_CREATE_ONLY | FILE_ACCESS_RW, 0);
    CHECK(f != 0 && ThreadGetError() == 0);
    CHECK(FileClose(f, FALSE) == 0);
    CHECK(ghal_fs_stat(H("SYSTEM/FS/D.TXT"), NULL) != GHAL_ERR_NOTFOUND);
    /* a standard path need not exist */
    FileSetStandardPath(SP_FONT);
    CHECK(FileGetCurrentPath(NULL, 0) == (DiskHandle) SP_FONT);
    CHECK(FileOpen("X.FNT", FILE_ACCESS_R) == 0 &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);

    /* current paths */
    CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") ==
	  (DiskHandle) SP_DOCUMENT);
    CHECK(FileCreateDir("SUB") == 0);
    CHECK(FileCreateDir("SUB") == ERROR_FILE_EXISTS ||
	  FileCreateDir("SUB") == ERROR_ACCESS_DENIED);
    CHECK(FileSetCurrentPath(0, "SUB") == (DiskHandle) SP_DOCUMENT);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !strcmp(buf, "SUB"));
    CHECK(FileSetCurrentPath(0, "NONE") == 0 &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !strcmp(buf, "SUB"));
    FilePushDir();
    /* above the standard path: a path below the top */
    CHECK(FileSetCurrentPath(0, "..\\..\\SYSTEM") == (DiskHandle) SP_TOP);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_TOP &&
	  !strcmp(buf, "SYSTEM"));
    CHECK(FileSetCurrentPath(0, "..\\..") == 0 &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);
    /* a leading backslash under a standard path starts at it (the
       asm skipped it), not at the top */
    CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "\\") ==
	  (DiskHandle) SP_DOCUMENT);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !buf[0]);
    CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "\\SUB") ==
	  (DiskHandle) SP_DOCUMENT);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !strcmp(buf, "SUB"));
    /* and so does it from the current path under one */
    CHECK(FileSetCurrentPath(0, "\\") == (DiskHandle) SP_DOCUMENT);
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !buf[0]);
    CHECK(FileSetCurrentPath((DiskHandle) 0x1230, "") == 0 &&
	  ThreadGetError() == ERROR_INVALID_VOLUME);
    FilePopDir();
    CHECK(FileGetCurrentPath(buf, sizeof(buf)) == (DiskHandle) SP_DOCUMENT &&
	  !strcmp(buf, "SUB"));
    caught = KFE_NONE;
    if (setjmp(catcher) == 0)
	FilePopDir();
    CHECK(caught == FILE_POP_DIR_WITHOUT_PUSH);

    /* a new thread starts with its creator's path */
    done = ThreadAllocSem(0);
    CHECK(ThreadCreate(PRIORITY_STANDARD, 0, Child, 512, 0x2340) != 0);
    ThreadPSem(done);
    CHECK(childDisk == (DiskHandle) SP_DOCUMENT && !strcmp(childPath, "SUB"));

    /* files: create, write, read, positions */
    f = FileCreate("C.TXT", FILE_CREATE_ONLY | FILE_ACCESS_RW, 0);
    CHECK(f != 0);
    CHECK(FileWrite(f, "0123456789", 10, FALSE) == 10 &&
	  ThreadGetError() == 0);
    CHECK(FileSize(f) == 10);
    CHECK(FilePos(f, 2, FILE_POS_START) == 2);
    CHECK(FileRead(f, buf, 3, FALSE) == 3 && !memcmp(buf, "234", 3));
    CHECK(FilePos(f, (dword) -2, FILE_POS_RELATIVE) == 3);
    CHECK(FilePos(f, (dword) -1, FILE_POS_END) == 9);
    CHECK(FileRead(f, buf, 5, FALSE) == 1 &&
	  ThreadGetError() == ERROR_SHORT_READ_WRITE && buf[0] == '9');
    /* a duplicate shares the position */
    g = FileDuplicateHandle(f);
    CHECK(g != 0 && g != f);
    CHECK(FilePos(g, 4, FILE_POS_START) == 4);
    CHECK(FileRead(f, buf, 1, FALSE) == 1 && buf[0] == '4');
    CHECK(FileClose(g, FALSE) == 0);
    CHECK(FileTruncate(f, 6, FALSE) == 0 && FileSize(f) == 6 &&
	  FilePos(f, 0, FILE_POS_RELATIVE) == 6);
    CHECK(FileCommit(f, FALSE) == 0);
    fdat = (dword) 12 << FDAT_HOUR_OFFSET | (dword) 34 << FDAT_MINUTE_OFFSET |
	   (dword) 28 << FDAT_2SECOND_OFFSET |
	   (dword) (2005 - FDAT_BASE_YEAR) << FDAT_YEAR_OFFSET |
	   (dword) 6 << FDAT_MONTH_OFFSET | (dword) 7 << FDAT_DAY_OFFSET;
    CHECK(FileSetDateAndTime(f, fdat) == 0);
    CHECK(FileGetDateAndTime(f) == fdat);
    CHECK(FileClose(f, FALSE) == 0);
    CHECK(FileCreate("C.TXT", FILE_CREATE_ONLY | FILE_ACCESS_RW, 0) == 0 &&
	  ThreadGetError() == ERROR_FILE_EXISTS);
    f = FileCreate("C.TXT", FILE_CREATE_NO_TRUNCATE | FILE_ACCESS_W, 0);
    CHECK(f && FileSize(f) == 6 && FileClose(f, FALSE) == 0);
    f = FileOpen("\\DOCUMENT\\SUB\\C.TXT", FILE_ACCESS_R | FILE_DENY_W);
    CHECK(f && FileRead(f, buf, 6, FALSE) == 6 && !memcmp(buf, "012345", 6));
    CHECK(FileWrite(f, "x", 1, FALSE) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED);
    /* FILE_NO_ERRORS (FileErrorCatchEnd): any error is fatal, a short
     * transfer too; without errors it passes, the flag word is tested
     * for bit 7 only (TRUE has it) */
    caught = KFE_NONE;
    if (setjmp(catcher) == 0)
	FileRead(f, buf, 7, FILE_NO_ERRORS);
    CHECK(caught == FILE_ERROR_NOT_EXPECTED);
    FilePos(f, 0, FILE_POS_START);
    caught = KFE_NONE;
    CHECK(FileRead(f, buf, 6, FILE_NO_ERRORS) == 6 && caught == KFE_NONE &&
	  !memcmp(buf, "012345", 6));
    FilePos(f, 0, FILE_POS_START);
    caught = KFE_NONE;
    if (setjmp(catcher) == 0)
	FileRead(f, buf, 40, TRUE);
    CHECK(caught == FILE_ERROR_NOT_EXPECTED);
    caught = KFE_NONE;
    if (setjmp(catcher) == 0)
	FileWrite(f, "x", 1, TRUE);	/* access denied on a read-only handle */
    CHECK(caught == FILE_ERROR_NOT_EXPECTED);
    CHECK(FileClose(f, FALSE) == 0);
    /* the access of a handle: write-only cannot read, and a new file
     * created for writing only is no exception (DOS extended open) */
    f = FileOpen("\\DOCUMENT\\SUB\\C.TXT", FILE_ACCESS_W);
    CHECK(f && FileRead(f, buf, 1, FALSE) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED);
    CHECK(FileWrite(f, "01", 2, FALSE) == 2 && FileClose(f, FALSE) == 0);
    f = FileCreate("WO.TXT", FILE_CREATE_ONLY | FILE_ACCESS_W, 0);
    CHECK(f && FileWrite(f, "wo", 2, FALSE) == 2 &&
	  FileRead(f, buf, 1, FALSE) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED);
    CHECK(FileClose(f, FALSE) == 0);
    f = FileCreate("WO.TXT", FILE_CREATE_NO_TRUNCATE | FILE_ACCESS_W, 0);
    CHECK(f && FileRead(f, buf, 1, FALSE) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED && FileClose(f, FALSE) == 0);
    f = FileCreate("RD.TXT", FILE_CREATE_ONLY | FILE_ACCESS_R, 0);
    CHECK(f && FileWrite(f, "x", 1, FALSE) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED && FileClose(f, FALSE) == 0);
    CHECK(FileDelete("WO.TXT") == 0 && FileDelete("RD.TXT") == 0);
    f = FileCreate("C.TXT", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW, 0);
    CHECK(f && FileSize(f) == 0 && FileClose(f, FALSE) == 0);
    CHECK(FileOpen("NONE.TXT", FILE_ACCESS_R) == 0 &&
	  ThreadGetError() == ERROR_FILE_NOT_FOUND);
    CHECK(FileOpen("NONE\\X.TXT", FILE_ACCESS_R) == 0 &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);

    /* by name: attributes, rename, delete, directories */
    CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") != 0);
    f = FileCreate("RO.TXT", FILE_CREATE_ONLY | FILE_ACCESS_RW, FA_RDONLY);
    CHECK(f && FileWrite(f, "ro", 2, FALSE) == 2 && FileClose(f, FALSE) == 0);
    CHECK((FileGetAttributes("RO.TXT") & FA_RDONLY) && ThreadGetError() == 0);
    CHECK(FileOpen("RO.TXT", FILE_ACCESS_W) == 0 &&
	  ThreadGetError() == ERROR_ACCESS_DENIED);
    CHECK(FileSetAttributes("RO.TXT", 0) == 0 &&
	  !(FileGetAttributes("RO.TXT") & FA_RDONLY));
    CHECK(FileSetAttributes("RO.TXT", FA_SUBDIR) == ERROR_ACCESS_DENIED);
    CHECK(FileGetAttributes("SUB") & FA_SUBDIR);
    CHECK(FileGetAttributes("NONE") == 0 &&
	  ThreadGetError() == ERROR_FILE_NOT_FOUND);
    CHECK(FileRename("SUB\\C.TXT", "A.TXT") == 0);	/* stays in SUB */
    f = FileOpen("SUB\\A.TXT", FILE_ACCESS_R);
    CHECK(f && FileClose(f, FALSE) == 0);
    CHECK(FileRename("RO.TXT", "SUB\\A.TXT") == ERROR_FILE_EXISTS);
    CHECK(FileRename("SUB\\A.TXT", "\\DOCUMENT\\B.TXT") == 0);
    CHECK(FileDelete("B.TXT") == 0);
    CHECK(FileDelete("B.TXT") == ERROR_FILE_NOT_FOUND);
    CHECK(FileDelete("SUB") == ERROR_ACCESS_DENIED);
    CHECK(FileCreateDir("SUB\\DEEP") == 0);
    CHECK(FileDeleteDir("SUB") == ERROR_DIRECTORY_NOT_EMPTY);
    CHECK(FileSetCurrentPath(0, "SUB\\DEEP") != 0);
    CHECK(FileDeleteDir(".") == ERROR_IS_CURRENT_DIRECTORY);
    CHECK(FileSetCurrentPath(0, "..\\..") == (DiskHandle) SP_DOCUMENT);
    CHECK(FileDeleteDir("SUB\\DEEP") == 0 && FileDeleteDir("SUB") == 0);
    CHECK(FileDelete("RO.TXT") == 0);

    /* drives and disks: the top directory is drive C of HostFS */
    {
	DiskHandle disk = DiskRegisterDisk(2);
	DiskInfoStruct info;
	char name[DRIVE_NAME_MAX_LENGTH + 1], dp[FILE_DISK_PATH_SIZE];
	DiskFindResult found;

	CHECK(disk != 0 && !(disk & DISK_IS_STD_PATH_MASK) &&
	      DiskRegisterDisk(2) == disk);
	CHECK(DiskGetDrive(disk) == 2 && DiskGetDrive((DiskHandle) SP_TOP) == 2);
	CHECK((DriveGetStatus(2) & DS_PRESENT) &&
	      (DriveGetStatus(2) & DS_TYPE) == DRIVE_FIXED);
	CHECK(DriveGetStatus(3) == 0 && DiskRegisterDisk(3) == 0 &&
	      ThreadGetError() == ERROR_INVALID_VOLUME);
	CHECK(DriveGetName(2, name, sizeof(name)) == name + 1 &&
	      !strcmp(name, "C") && DriveGetName(2, name, 1) == NULL);
	CHECK(DriveGetDefaultMedia(2) == MEDIA_FIXED_DISK);
	CHECK(DiskCheckWritable(disk) && DiskCheckUnnamed(disk));
	CHECK(DiskGetVolumeInfo(disk, &info) == 0 && info.DIS_blockSize &&
	      info.DIS_totalSpace > 0 && info.DIS_freeSpace >= 0);
	/* no volume name: a made-up one (FSDGenNameless) */
	{
	    char vol[VOLUME_NAME_LENGTH_ZT];

	    DiskGetVolumeName(disk, vol);
	    CHECK(!strncmp(vol, "Unnamed", 7) &&
		  DiskFind(vol, &found) == disk && found == DFR_UNIQUE);
	}
	f = FileCreate("DISK.TXT", FILE_CREATE_ONLY | FILE_ACCESS_RW, 0);
	CHECK(f && FileGetDiskHandle(f) == disk && DiskCheckInUse(disk));
	CHECK(FileClose(f, FALSE) == 0 && !DiskCheckInUse(disk));
	/* a path on the disk, and with the drive's name */
	CHECK(FileSetCurrentPath(disk, "DOCUMENT") == disk);
	CHECK(FileGetCurrentPath(buf, sizeof(buf)) == disk &&
	      !strcmp(buf, "DOCUMENT"));
	CHECK(FileResolve("DISK.TXT", dp, sizeof(dp)) != NULL &&
	      !strcmp(dp, "\\DOCUMENT\\DISK.TXT"));
	f = FileOpen("DISK.TXT", FILE_ACCESS_R);
	CHECK(f && FileClose(f, FALSE) == 0);
	CHECK(FileSetCurrentPath(disk, "..") == 0 &&
	      ThreadGetError() == ERROR_PATH_NOT_FOUND);
	CHECK(FileSetCurrentPath((DiskHandle) SP_SYSTEM, "c:\\DOCUMENT") == disk);
	f = FileOpen("C:DOCUMENT\\DISK.TXT", FILE_ACCESS_R);
	CHECK(f && FileClose(f, FALSE) == 0);
	CHECK(FileOpen("Q:\\DISK.TXT", FILE_ACCESS_R) == 0 &&
	      ThreadGetError() == ERROR_INVALID_VOLUME);
	CHECK(FileDelete("\\DOCUMENT\\DISK.TXT") == 0);
	CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") ==
	      (DiskHandle) SP_DOCUMENT);
    }

    /* copying and moving, on a disk and between two (a second HostFS
     * drive D) */
    {
	static const byte token[6] = {'T', 'O', 'K', 'N', 1, 0};
	byte tk[6];
	char nm[FILE_LONGNAME_BUFFER_SIZE];
	word type;
	DiskHandle dd;

	CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") != 0);
	f = FileCreate("ORIG.TXT", FILE_CREATE_ONLY | FCF_NATIVE |
		       FILE_ACCESS_RW, 0);
	CHECK(f && FileWrite(f, "native", 6, FALSE) == 6 &&
	      FileClose(f, FALSE) == 0);
	f = FileCreate("Geos Orig", FILE_CREATE_ONLY | FILE_ACCESS_RW, 0);
	CHECK(f && FileWrite(f, "geosdata", 8, FALSE) == 8 &&
	      FileClose(f, FALSE) == 0);
	CHECK(FileSetPathExtAttributes("Geos Orig", FEA_TOKEN, token, 6) == 0);
	CHECK(FileSetAttributes("ORIG.TXT", FA_RDONLY) == 0);

	CHECK(FileCopy("ORIG.TXT", "COPY.TXT", 0, 0) == 0);
	f = FileOpen("COPY.TXT", FILE_ACCESS_R);
	CHECK(f && FileRead(f, buf, 10, FALSE) == 6 && !memcmp(buf, "native", 6));
	CHECK(f && FileClose(f, FALSE) == 0);
	CHECK(FileGetAttributes("COPY.TXT") & FA_RDONLY);
	CHECK(FileCopy("Geos Orig", "Geos Copy", 0, 0) == 0);
	CHECK(FileCopy("Geos Orig", "\\DOCUMENT\\Geos Copy", 0, 0) == 0);
	CHECK(FileCopy("Geos Orig", "Geos Orig", 0, 0) == 0);
	f = FileOpen("Geos Copy", FILE_ACCESS_R);
	CHECK(f && FileSize(f) == 8 && FileRead(f, buf, 8, FALSE) == 8 &&
	      !memcmp(buf, "geosdata", 8));
	CHECK(f && FileClose(f, FALSE) == 0);
	CHECK(FileGetPathExtAttributes("Geos Copy", FEA_TOKEN, tk, 6) == 0 &&
	      !memcmp(tk, token, 6));
	CHECK(FileGetPathExtAttributes("Geos Copy", FEA_NAME, nm,
				       sizeof(nm)) == 0 &&
	      !strcmp(nm, "Geos Copy"));
	CHECK(FileGetPathExtAttributes("Geos Copy", FEA_FILE_TYPE, &type,
				       2) == 0 && type == GFT_DATA);
	f = FileOpen("Geos Orig", FILE_ACCESS_R);
	CHECK(f && FileSize(f) == 8 && FileClose(f, FALSE) == 0);
	CHECK(FileCopy("NONE", "X.TXT", 0, 0) == ERROR_FILE_NOT_FOUND);
	CHECK(FileCopy("ORIG.TXT", "NONE\\X.TXT", 0, 0) ==
	      ERROR_PATH_NOT_FOUND);
	/* paths relative to a standard path given as the disk */
	CHECK(FileSetCurrentPath((DiskHandle) SP_TOP, "") != 0);
	CHECK(FileCopy("Geos Orig", "Geos Std", (DiskHandle) SP_DOCUMENT,
		       (DiskHandle) SP_DOCUMENT) == 0);
	CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") != 0);
	CHECK(FileDelete("Geos Std") == 0);

	/* moving within the disk */
	CHECK(FileCreateDir("MDIR") == 0);
	CHECK(FileMove("ORIG.TXT", "\\DOCUMENT\\MDIR\\ORIG.TXT", 0, 0) == 0);
	CHECK(FileGetAttributes("ORIG.TXT") == 0 &&
	      ThreadGetError() == ERROR_FILE_NOT_FOUND);
	CHECK(FileMove("COPY.TXT", "MDIR\\ORIG.TXT", 0, 0) ==
	      ERROR_FILE_EXISTS);
	CHECK(FileMove("Geos Orig", "MDIR\\Geos Moved", 0, 0) == 0);
	CHECK(FileGetPathExtAttributes("MDIR\\Geos Moved", FEA_NAME, nm,
				       sizeof(nm)) == 0 &&
	      !strcmp(nm, "Geos Moved"));

	/* between disks: copied and deleted; not a directory */
	CHECK(ghal_fs_mkdir(H("DDRIVE")) == GHAL_OK);
	CHECK(FSDInitDrive(3, "D", DS_PRESENT | DRIVE_FIXED, MEDIA_FIXED_DISK,
			   &hostFSDriver, HostFSDriveData(H("DDRIVE"))));
	dd = DiskRegisterDisk(3);
	CHECK(dd != 0 && dd != DiskRegisterDisk(2));
	/* saved and restored, in the DOS16 FSSavedDisk layout */
	{
	    byte sv[64];
	    word n = 10;

	    CHECK(!DiskSave(dd, sv, &n) && n == 28 + 3);
	    n = sizeof(sv);
	    CHECK(DiskSave(dd, sv, &n) && n == 31 &&
		  sv[28] == 'D' && sv[29] == ':' && sv[30] == 0 &&
		  sv[14] == 0 &&		/* the primary driver */
		  sv[26] == 31 && sv[27] == 0);	/* FSSD_private */
	    CHECK(DiskRestore(sv, NULL) == dd && ThreadGetError() == 0);
	    /* a made-up name, as DOS16 gave a disk without one */
	    CHECK(!strncmp((char *) sv, "Unnamed", 7) &&
		  DiskCheckUnnamed(dd));
	    n = sizeof(sv);
	    CHECK(DiskSave((DiskHandle) SP_DOCUMENT, sv, &n) && n == 3 &&
		  sv[0] == 0 && DiskRestore(sv, NULL) == SP_DOCUMENT);
	    n = sizeof(sv);
	    CHECK(DiskSave(dd, sv, &n));
	    sv[28] = 'Q';			/* no drive Q */
	    CHECK(DiskRestore(sv, NULL) == 0 &&
		  ThreadGetError() == DRE_DRIVE_NO_LONGER_EXISTS);
	}
	CHECK(FileMove("Geos Copy", "\\Geos On D", 0, dd) == 0);
	CHECK(FileGetAttributes("Geos Copy") == 0 &&
	      ThreadGetError() == ERROR_FILE_NOT_FOUND);
	f = FileOpen("D:\\Geos On D", FILE_ACCESS_R);
	CHECK(f && FileRead(f, buf, 8, FALSE) == 8 &&
	      !memcmp(buf, "geosdata", 8));
	CHECK(f && FileGetDiskHandle(f) == dd && FileClose(f, FALSE) == 0);
	CHECK(FileGetPathExtAttributes("D:\\Geos On D", FEA_TOKEN, tk, 6) ==
	      0 && !memcmp(tk, token, 6));
	CHECK(FileMove("COPY.TXT", "D:\\COPY.TXT", 0, 0) == 0);
	CHECK((FileGetAttributes("D:\\COPY.TXT") & FA_RDONLY) &&
	      FileGetAttributes("COPY.TXT") == 0);
	CHECK(FileMove("MDIR", "\\MDIR", 0, dd) == ERROR_DIFFERENT_DEVICE);
	CHECK(FileRename("D:\\COPY.TXT", "\\DOCUMENT\\COPY.TXT") ==
	      ERROR_DIFFERENT_DEVICE);

	CHECK(FileSetAttributes("D:\\COPY.TXT", 0) == 0 &&
	      FileDelete("D:\\COPY.TXT") == 0 &&
	      FileDelete("D:\\Geos On D") == 0);
	CHECK(FileSetAttributes("MDIR\\ORIG.TXT", 0) == 0 &&
	      FileDelete("MDIR\\ORIG.TXT") == 0 &&
	      FileDelete("MDIR\\Geos Moved") == 0 && FileDeleteDir("MDIR") == 0);
    }

    /* temporary files, record locks, a file read into a block */
    {
	char tmp[40];
	FileHandle g, h;
	MemHandle mh;
	char *b;

	CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") != 0);
	strcpy(tmp, "");
	f = FileCreateTempFile(tmp, FILE_ACCESS_RW, 0);
	CHECK(f != 0 && strlen(tmp) == 12 && !strcmp(tmp + 8, ".TMP"));
	strcpy(buf, tmp);
	strcpy(tmp, "\\DOCUMENT");
	g = FileCreateTempFile(tmp, FCF_NATIVE | FILE_ACCESS_RW, 0);
	CHECK(g != 0 && strlen(tmp) == 9 + 1 + 12 && tmp[9] == '\\' &&
	      strcmp(tmp + 10, buf));
	CHECK(f && FileWrite(f, "line one\r\nline two", 18, FALSE) == 18);

	/* a region is locked against the other opens of the file */
	h = FileOpen(buf, FILE_ACCESS_RW | FILE_DENY_NONE);
	CHECK(h != 0);
	CHECK(FileLockRecord(f, 0, 10) == 0);
	CHECK(FileLockRecord(h, 5, 10) == ERROR_ALREADY_LOCKED);
	CHECK(FileLockRecord(h, 10, 5) == 0);
	CHECK(FileUnlockRecord(h, 10, 4) == ERROR_ALREADY_LOCKED);
	CHECK(FileUnlockRecord(h, 10, 5) == 0);
	CHECK(FileLockRecord(g, 0, 10) == 0);	/* another file */
	CHECK(h && FileClose(h, FALSE) == 0);
	CHECK(FileClose(f, FALSE) == 0);	/* frees its lock */
	h = FileOpen(buf, FILE_ACCESS_RW);
	CHECK(h && FileLockRecord(h, 0, 100) == 0 &&
	      FileClose(h, FALSE) == 0);
	CHECK(g && FileClose(g, FALSE) == 0);

	mh = FileOpenAndRead(FOARF_ADD_CRLF | FOARF_ADD_EOF |
			     FOARF_NULL_TERMINATE | FILE_ACCESS_R, buf, &h);
	CHECK(mh != 0 && h != 0);
	if (mh) {
	    b = MemLock(mh);
	    CHECK(MemGetInfo(mh, MGIT_SIZE) >= 22 &&
		  !memcmp(b, "line one\r\nline two\r\n\x1a", 21) && b[21] == 0);
	    MemFree(mh);
	}
	CHECK(h && FileClose(h, FALSE) == 0);
	CHECK(FileOpenAndRead(FILE_ACCESS_R, "NONE.TXT", &h) == 0 &&
	      ThreadGetError() == ERROR_FILE_NOT_FOUND);
	CHECK(FileDelete(buf) == 0 && FileDelete(tmp) == 0);
    }

    /* a VM file of PC/GEOS 1.X: named by its old header, GFT_OLD_VM,
     * its data from byte 0; renaming writes the old header */
    {
	unsigned char old[80];
	word type = 0;
	char nm[FILE_LONGNAME_BUFFER_SIZE], tk[6];

	memset(old, 0, sizeof(old));
	old[0] = 'G' | 0x80; old[1] = 'E'; old[2] = 'O' | 0x80; old[3] = 'S';
	old[4] = 1;				/* GFTO_VM */
	strcpy((char *) old + 32, "Old Document");
	CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, "") != 0);
	f = FileCreate("OLD.000", FCF_NATIVE | FILE_CREATE_ONLY |
		       FILE_ACCESS_RW, 0);
	CHECK(f && FileWrite(f, old, sizeof(old), FALSE) == sizeof(old) &&
	      FileClose(f, FALSE) == 0);
	CHECK(FileGetPathExtAttributes("Old Document", FEA_FILE_TYPE, &type,
				       2) == 0 && type == GFT_OLD_VM);
	CHECK(FileGetPathExtAttributes("Old Document", FEA_TOKEN, tk, 6) ==
	      ERROR_ATTR_NOT_FOUND);
	f = FileOpen("Old Document", FILE_ACCESS_R);
	CHECK(f && FileSize(f) == sizeof(old) &&
	      FileRead(f, buf, 4, FALSE) == 4 && !memcmp(buf, old, 4) &&
	      FileClose(f, FALSE) == 0);
	CHECK(FileRename("Old Document", "Renamed Old") == 0);
	CHECK(FileGetPathExtAttributes("Renamed Old", FEA_NAME, nm,
				       sizeof(nm)) == 0 &&
	      !strcmp(nm, "Renamed Old"));
	f = FileOpen("Renamed Old", FILE_ACCESS_R);
	CHECK(f && FileRead(f, buf, 48, FALSE) == 48 &&
	      !memcmp(buf, old, 32) && !strcmp(buf + 32, "Renamed Old") &&
	      FileClose(f, FALSE) == 0);
	CHECK(FileDelete("Renamed Old") == 0);
    }

    /* every handle is gone again (the child thread's too) */
    f = FileOpen("\\SYSTEM\\FS\\D.TXT", FILE_ACCESS_R);
    CHECK(f != 0);
    FileFreeHandle(f);
    ThreadFreeSem(done);
    CHECK(HandleCountUsed() == base);

    Cleanup();
    CHECK(ghal_fs_stat(top, NULL) == GHAL_ERR_NOTFOUND);
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
