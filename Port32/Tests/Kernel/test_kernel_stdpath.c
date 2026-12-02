/*
 * test_kernel_stdpath.c -- standard paths spread over several
 * directories by [paths] of the init file (File/filePath.c), on every
 * host.
 *
 * The top directory, and a second HostFS drive D with directories that
 * [paths] adds to DOCUMENT (two of them), to the top (so D:\NET\SYSTEM
 * belongs to SYSTEM), an entry on an unknown drive and a relative one
 * (below the top: PRIVDATA in SHARED\PRIV).  Checked: files
 * found at the first place that has them (the local one first), a
 * current path that exists only at a later place, FileEnum over all
 * places with names hidden by earlier ones, new files in the first place
 * whose directory exists, deleting and renaming where the file is,
 * FileCopy and FileCopyLocal, VMOpen, and the [paths] keys.
 */
#include "kernelC.h"
#include "ghal.h"
#include "hostfs.h"
#include <initfile.h>
#include <fileEnum.h>
#include <vm.h>

#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260];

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

/* the host path of `rel' ('/' separated) below the top */
static const char *H(const char *rel)
{
    static char buf[2][400];
    static int which;
    char *p = buf[which ^= 1];

    sprintf(p, "%s%c%s", top, HostFSSep(), rel);
    for (; *p; p++)
	if (*p == '/')
	    *p = HostFSSep();
    return buf[which];
}

static void Dir(const char *rel)
{
    CHECK(ghal_fs_mkdir(H(rel)) == GHAL_OK);
}

static void Put(const char *rel, const char *text)
{
    ghal_file *f;
    size_t done;

    CHECK(ghal_fs_open(H(rel), GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, text, strlen(text), &done);
    ghal_fs_close(f);
}

static Boolean Exists(const char *rel)
{
    ghal_fs_info info;

    return ghal_fs_stat(H(rel), &info) == GHAL_OK;
}

/* the text of the GEOS file `name' ("" if it cannot be opened) */
static const char *Get(const char *name)
{
    static char buf[40];
    FileHandle fh = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    word n;

    buf[0] = 0;
    if (fh) {
	n = FileRead(fh, buf, sizeof(buf) - 1, FALSE);
	buf[n] = 0;
	FileClose(fh, FALSE);
    }
    return buf;
}

static void Upper(char *s)
{
    for (; *s; s++)
	if (*s >= 'a' && *s <= 'z')
	    *s = (char) (*s - 'a' + 'A');
}

/* the names in the current directory, sorted, upper case */
static word Names(char *out)
{
    FileEnumParams p;
    MemHandle mh = 0;
    word n, i, j, nf;
    FileLongName *e;
    char names[16][FILE_LONGNAME_BUFFER_SIZE];

    memset(&p, 0, sizeof(p));
    p.FEP_searchFlags = FESF_NON_GEOS | FESF_DIRS;
    p.FEP_returnAttrs = (void *) FESRT_NAME;
    p.FEP_returnSize = sizeof(FileLongName);
    p.FEP_bufSize = FE_BUFSIZE_UNLIMITED;
    n = FileEnum(&p, &mh, &nf);
    *out = 0;
    if (n == (word) -1)
	return n;
    e = mh ? MemLock(mh) : NULL;
    for (i = 0; i < n && i < 16; i++) {
	strcpy(names[i], e[i]);
	Upper(names[i]);
	for (j = i; j > 0 && strcmp(names[j - 1], names[j]) > 0; j--) {
	    char x[FILE_LONGNAME_BUFFER_SIZE];
	    strcpy(x, names[j]);
	    strcpy(names[j], names[j - 1]);
	    strcpy(names[j - 1], x);
	}
    }
    for (i = 0; i < n && i < 16; i++) {
	if (i)
	    strcat(out, "|");
	strcat(out, names[i]);
    }
    if (mh)
	MemFree(mh);
    return n;
}

int main(int argc, char **argv)
{
    char names[400], *slash;
    dword base;
    FileHandle fh;
    VMFileHandle vf;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    kernelCurrentGeode = 0x2340;
    strncpy(top, argv[0], sizeof(top) - 8);
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash)
	strcpy(slash + 1, "GSTOP");
    else
	strcpy(top, "GSTOP");
    RemoveTree(top);
    CHECK(ghal_fs_mkdir(top) == GHAL_OK);

    Dir("DOCUMENT");
    Put("DOCUMENT/local.txt", "local");
    Put("DOCUMENT/both.txt", "local both");
    Dir("DDRIVE");
    Dir("DDRIVE/DOCS");
    Put("DDRIVE/DOCS/remote.txt", "remote");
    Put("DDRIVE/DOCS/both.txt", "remote both");
    Dir("DDRIVE/DOCS/SUB");
    Put("DDRIVE/DOCS/SUB/deep.txt", "deep");
    Dir("DDRIVE/MOREDOCS");
    Put("DDRIVE/MOREDOCS/more.txt", "more");
    Dir("DDRIVE/NET");
    Dir("DDRIVE/NET/DOCUMENT");
    Put("DDRIVE/NET/DOCUMENT/net.txt", "net");
    Dir("DDRIVE/NET/SYSTEM");
    Put("DDRIVE/NET/SYSTEM/sys.txt", "sys");
    Dir("SHARED");
    Dir("SHARED/PRIV");
    Put("SHARED/PRIV/p.txt", "priv");
    Put("geos.ini",
	"[paths]\r\n"
	"document = {\r\n"
	"D:\\DOCS\r\n"
	"   D:\\MOREDOCS\r\n"
	"}\r\n"
	"top = D:\\NET\r\n"
	"privdata = SHARED\\PRIV \\ROOTED\r\n"
	"systemfs = Q:\\NOWHERE\r\n");

    FileSetTopHostPath(top);
    KernelThreadInit(PRIORITY_STANDARD);
    CHECK(FSDInitDrive(3, "D", DS_PRESENT | DRIVE_FIXED, MEDIA_FIXED_DISK,
		       &hostFSDriver, HostFSDriveData(H("DDRIVE"))));
    FileInitStdPaths();
    base = HandleCountUsed();

    /* found at the first place that has it */
    FileSetStandardPath(SP_DOCUMENT);
    CHECK(!strcmp(Get("local.txt"), "local"));
    CHECK(!strcmp(Get("both.txt"), "local both"));
    CHECK(!strcmp(Get("remote.txt"), "remote"));
    CHECK(!strcmp(Get("more.txt"), "more"));
    CHECK(!strcmp(Get("net.txt"), "net"));
    CHECK(!strcmp(Get("SUB\\deep.txt"), "deep"));
    CHECK(!FileOpen("nothere.txt", FILE_ACCESS_R) &&
	  ThreadGetError() == ERROR_FILE_NOT_FOUND);
    CHECK((FileGetAttributes("remote.txt") & ~FA_ARCHIVE) == 0 &&
	  ThreadGetError() == 0);
    CHECK(!strcmp(Get("\\SYSTEM\\sys.txt"), "sys"));
    CHECK(!strcmp(Get("D:\\DOCS\\remote.txt"), "remote"));

    /* a relative [paths] element is below the top (one at a root with
     * no drive is not used) */
    FileSetStandardPath(SP_PRIVATE_DATA);
    CHECK(!strcmp(Get("p.txt"), "priv"));
    FileSetStandardPath(SP_DOCUMENT);

    /* the standard path tree: SYSAPPL below SYSTEM below the top, not
     * below itself or WORLD */
    CHECK(FileStdPathCheckIfSubDir(SP_SYSTEM, SP_SYS_APPLICATION) == 0);
    CHECK(FileStdPathCheckIfSubDir(SP_TOP, SP_SYS_APPLICATION) == 0);
    CHECK(FileStdPathCheckIfSubDir(SP_APPLICATION, SP_SYS_APPLICATION) != 0);
    CHECK(FileStdPathCheckIfSubDir(SP_SYSTEM, SP_SYSTEM) != 0);
    CHECK(FileStdPathCheckIfSubDir(SP_NOT_STANDARD_PATH, SP_SYSTEM) != 0);

    /* all places, both.txt once */
    CHECK(Names(names) == 6 &&
	  !strcmp(names, "BOTH.TXT|LOCAL.TXT|MORE.TXT|NET.TXT|REMOTE.TXT|SUB"));

    /* a current path only at a later place */
    CHECK(FileSetCurrentPath(SP_DOCUMENT, "SUB") == SP_DOCUMENT);
    CHECK(!strcmp(Get("deep.txt"), "deep"));
    CHECK(Names(names) == 1 && !strcmp(names, "DEEP.TXT"));
    CHECK(FileSetCurrentPath(SP_DOCUMENT, "NOSUCH") == 0 &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);
    CHECK(Names(names) == 1);		/* still in SUB */

    /* full paths: the logical path of a standard path from the top's
     * root, "." and ".." taken out */
    {
	char buf[80], *b;
	const char *q;
	DiskHandle dh, dd;
	FileAttrs fa;

#define FCFP(disk, tail, drv) (b = buf, FileConstructFullPath(&b, \
	sizeof(buf), disk, tail, drv))
	dh = FCFP(0, "x.txt", TRUE);
	CHECK(dh == FileTopDisk() && !strcmp(buf, "C:\\DOCUMENT\\SUB\\x.txt") &&
	      *b == 0 && b == buf + strlen(buf));
	CHECK(FCFP(SP_DOCUMENT, "A\\..\\B\\.\\c", FALSE) == FileTopDisk() &&
	      !strcmp(buf, "\\DOCUMENT\\B\\c"));
	CHECK(FCFP(SP_DOCUMENT, "..\\..\\..\\x", FALSE) &&
	      !strcmp(buf, "\\x"));
	/* absolute below a standard path: from the standard path */
	CHECK(FCFP(SP_DOCUMENT, "\\y", FALSE) && !strcmp(buf, "\\DOCUMENT\\y"));
	CHECK(FCFP(0, "\\y\\", FALSE) && !strcmp(buf, "\\DOCUMENT\\y"));
	CHECK(FCFP(SP_TOP, "", FALSE) && !strcmp(buf, "\\"));
	CHECK(FCFP(SP_FILE_SYSTEM_DRIVERS, "", TRUE) &&
	      !strcmp(buf, "C:\\SYSTEM\\FS"));
	dd = FCFP(0, "D:\\DOCS\\x", FALSE);
	CHECK(dd && dd != FileTopDisk() && !strcmp(buf, "\\DOCS\\x"));
	CHECK(FCFP(dd, "\\DOCS\\.\\x", TRUE) == dd &&
	      !strcmp(buf, "D:\\DOCS\\x"));
	CHECK(FCFP(0, "D:\\DOCS", TRUE) == 0 && !strcmp(buf, "D:\\DOCS"));
	b = buf;
	CHECK(FileConstructFullPath(&b, 8, SP_DOCUMENT, "LONGNAME", FALSE)
	      == 0 && ThreadGetError() == ERROR_PATH_TOO_LONG);

	/* the standard path a full path is in */
	q = "C:\\SYSTEM\\FS\\foo";
	CHECK(FileParseStandardPath(0, &q) == SP_FILE_SYSTEM_DRIVERS &&
	      !strcmp(q, "foo"));
	q = "\\DOCUMENT";
	CHECK(FileParseStandardPath(FileTopDisk(), &q) == SP_DOCUMENT &&
	      *q == 0);
	q = "\\PRINTER\\x";
	CHECK(FileParseStandardPath(SP_SYSTEM, &q) == SP_PRINTER_DRIVERS &&
	      !strcmp(q, "x"));
	q = "\\NOPE\\x";
	CHECK(FileParseStandardPath(FileTopDisk(), &q) == SP_TOP &&
	      !strcmp(q, "NOPE\\x"));
	q = "D:\\DOCS";
	CHECK(FileParseStandardPath(0, &q) == SP_NOT_STANDARD_PATH &&
	      !strcmp(q, "D:\\DOCS"));
	q = "\\DOCS";
	CHECK(FileParseStandardPath(dd, &q) == SP_NOT_STANDARD_PATH);

	/* the actual path: the first place that has it */
	FileSetStandardPath(SP_DOCUMENT);
#define FRSP(tail, fl) (b = buf, FileResolveStandardPath(&b, sizeof(buf), \
	tail, fl, &fa))
	CHECK(FRSP("remote.txt", FRSPF_ADD_DRIVE_NAME) == dd &&
	      !strcmp(buf, "D:\\DOCS\\remote.txt") && !(fa & FA_SUBDIR));
	CHECK(FRSP("local.txt", 0) == FileTopDisk() &&
	      !strcmp(buf, "\\DOCUMENT\\local.txt"));
	CHECK(FRSP("SUB", FRSPF_ADD_DRIVE_NAME) == dd &&
	      !strcmp(buf, "D:\\DOCS\\SUB") && (fa & FA_SUBDIR));
	CHECK(FRSP("net.txt", 0) == dd && !strcmp(buf, "\\NET\\DOCUMENT\\net.txt"));
	CHECK(FRSP("nothere.txt", 0) == 0 &&
	      ThreadGetError() == ERROR_FILE_NOT_FOUND);
	CHECK(FRSP("nothere.txt", FRSPF_RETURN_FIRST_DIR) == FileTopDisk() &&
	      !strcmp(buf, "\\DOCUMENT\\nothere.txt") && fa == 0);
#undef FRSP
#undef FCFP
	CHECK(FileSetCurrentPath(SP_DOCUMENT, "SUB") == SP_DOCUMENT);
    }

    /* new files: the first place whose directory exists */
    fh = FileCreate("new2.txt", FCF_NATIVE | FILE_CREATE_ONLY |
		    FILE_ACCESS_RW, 0);
    CHECK(fh != 0);
    if (fh)
	FileClose(fh, FALSE);
    CHECK(Exists("DDRIVE/DOCS/SUB/new2.txt"));
    FileSetStandardPath(SP_DOCUMENT);
    fh = FileCreate("new.txt", FCF_NATIVE | FILE_CREATE_ONLY |
		    FILE_ACCESS_RW, 0);
    CHECK(fh != 0);
    if (fh)
	FileClose(fh, FALSE);
    CHECK(Exists("DOCUMENT/new.txt"));
    CHECK(FileCreateDir("SUB\\NEWDIR") == 0 &&
	  Exists("DDRIVE/DOCS/SUB/NEWDIR"));

    /* deleting and renaming where the file is */
    CHECK(FileDelete("remote.txt") == 0 && !Exists("DDRIVE/DOCS/remote.txt"));
    CHECK(FileRename("more.txt", "more2.txt") == 0 &&
	  Exists("DDRIVE/MOREDOCS/more2.txt"));
    CHECK(FileDelete("both.txt") == 0 && Exists("DDRIVE/DOCS/both.txt"));
    CHECK(!strcmp(Get("both.txt"), "remote both"));

    /* copies: FileCopy finds the source, FileCopyLocal does not */
    CHECK(FileCopy("net.txt", "copy.txt", 0, 0) == 0 &&
	  Exists("DOCUMENT/copy.txt"));
    CHECK(FileCopyLocal("net.txt", "copy2.txt", 0, 0) ==
	  ERROR_FILE_NOT_FOUND);

    /* VM files too */
    FileSetCurrentPath(SP_DOCUMENT, "SUB");
    vf = VMOpen("vmfile", VMAF_FORCE_READ_WRITE, VMO_CREATE_ONLY, 0);
    CHECK(vf != 0);
    /* a GEOS file: its host name may be a DOS name */
    FileGetAttributes("D:\\DOCS\\SUB\\vmfile");
    CHECK(ThreadGetError() == 0);
    if (vf)
	VMClose(vf, FALSE);
    FileSetStandardPath(SP_DOCUMENT);
    vf = VMOpen("SUB\\vmfile", VMAF_FORCE_READ_WRITE, VMO_OPEN, 0);
    CHECK(vf != 0);
    if (vf)
	VMClose(vf, FALSE);

    /* SYSTEM gets D:\NET\SYSTEM from "top"; FS a place on an unknown
     * drive, and no directory at the others */
    FileSetStandardPath(SP_SYSTEM);
    CHECK(!strcmp(Get("sys.txt"), "sys"));
    CHECK(!FileOpen("nothere.txt", FILE_ACCESS_R) &&
	  ThreadGetError() == ERROR_FILE_NOT_FOUND);
    FileSetStandardPath(SP_FILE_SYSTEM_DRIVERS);
    CHECK(!FileOpen("sys.txt", FILE_ACCESS_R) &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);
    CHECK(Names(names) == 0);

    /* a directory added to FS, and taken away again */
    CHECK(FileAddStandardPathDirectory("D:\\DOCS", SP_FILE_SYSTEM_DRIVERS,
				       0) == 0 &&
	  FileAddStandardPathDirectory("d:\\docs", SP_FILE_SYSTEM_DRIVERS,
				       0) == 0);
    CHECK(!strcmp(Get("both.txt"), "remote both"));
    CHECK(FileDeleteStandardPathDirectory("D:\\DOCS",
					  SP_FILE_SYSTEM_DRIVERS) == 0 &&
	  FileDeleteStandardPathDirectory("D:\\DOCS",
					  SP_FILE_SYSTEM_DRIVERS) ==
	  ERROR_PATH_NOT_FOUND);
    CHECK(!FileOpen("both.txt", FILE_ACCESS_R) &&
	  ThreadGetError() == ERROR_PATH_NOT_FOUND);

    /* the IDs of the places of DOCUMENT: the top's, then D's three */
    FileSetStandardPath(SP_DOCUMENT);
    {
	MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
	ChunkHandle ch = FileGetCurrentPathIDs(mh);
	FilePathID *ids;

	CHECK(ch != 0);
	if (ch) {
	    MemLock(mh);
	    ids = LMemDerefHandles(mh, ch);
	    CHECK(LMemGetChunkSizeHandles(mh, ch) == 4 * sizeof(FilePathID) &&
		  ids[0].FPID_disk == DiskRegisterDisk(2) &&
		  ids[1].FPID_disk == DiskRegisterDisk(3) &&
		  ids[3].FPID_disk == ids[1].FPID_disk &&
		  ids[1].FPID_id != ids[2].FPID_id);
	    MemUnlock(mh);
	}
	MemFree(mh);
    }

    FileSetStandardPath(SP_TOP);
    CHECK(FileDelete("geos.ini") == 0);
    InitFileReset();
    FileInitStdPaths();		/* no [paths]: only the top */
    FileSetStandardPath(SP_DOCUMENT);
    CHECK(!strcmp(Get("net.txt"), ""));
    FileSetStandardPath(SP_TOP);
    CHECK(HandleCountUsed() == base);
    RemoveTree(top);
    printf(fails ? "FAILED\n" : "ok\n");
    return fails != 0;
}
