/*
 * test_convert.c -- the 1.X document conversion library (Library/Convert,
 * convert.geo): 1.X VM files made 2.0 VM files in place.
 *
 *   1. a 1.X VM file made here (two blocks, one the DB map, a free
 *      handle, the old attributes) is GFT_OLD_VM under its old long name
 *      (HostFS), read-only; ConvertVMFile makes a 2.0 VM file of it: the
 *      attributes of its old header, the blocks where they were, the DB
 *      id and VMH_dbMapBlock, the attributes changed as the asm does;
 *   2. a 2.0 file is refused and stays as it is;
 *   3. ConvertGetVMBlockList / ConvertDeleteViaBlockList;
 *   4. real 1.X documents, if there are any: the directory
 *      $GEOS12_DOCS (by default the DOCUMENT directory of an installed
 *      GeoWorks Ensemble 1.2, ~/mars/.tmptest/geos12/inst/GEOWORKS/
 *      DOCUMENT, never in the repository); each is converted and opened
 *      as a VM file, its map block there.
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>
#include <vm.h>
#include <file.h>
#include <fileEnum.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   styles_geode[], text_geode[], spline_geode[],
			   bitmap_geode[], grobj_geode[], convert_geode[],
			   berkeley_fnt[], vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size,
			   color_geode_size, styles_geode_size,
			   text_geode_size, spline_geode_size,
			   bitmap_geode_size, grobj_geode_size,
			   convert_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define GEODE	0x2340

static char top[260], sep = '/';

/* a directory (no data) or a file of the GEOS top */
static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the entries of the library (convert.gp) */
typedef word _pascal ConvertVMFileFunc(const char *path, DiskHandle disk);
typedef MemHandle _pascal ConvertGetVMBlockListFunc(VMFileHandle file);
typedef void _pascal ConvertDeleteViaBlockListFunc(VMFileHandle file,
						   MemHandle list);
static ConvertVMFileFunc *convertVMFile;
static ConvertGetVMBlockListFunc *getBlockList;
static ConvertDeleteViaBlockListFunc *deleteViaBlockList;

static void Set16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char) v;
    p[1] = (unsigned char) (v >> 8);
}

static void Set32(unsigned char *p, unsigned long v)
{
    Set16(p, (unsigned) (v & 0xffff));
    Set16(p + 2, (unsigned) (v >> 16));
}

/* the 1.X file of step 1: GeosFileHeaderOld (200), the VM part (8), two
 * blocks of 16 bytes at 208 and 224, the header (80 bytes) at 240 */
#define OLD_HDR_POS	240
#define OLD_HDR_SIZE	80
#define BLOCK_A		0x2c
#define BLOCK_B		0x38
#define FREE_C		0x44
static unsigned char oldFile[OLD_HDR_POS + OLD_HDR_SIZE];

static void MakeOldFile(void)
{
    unsigned char *h = oldFile + OLD_HDR_POS;

    memset(oldFile, 0, sizeof(oldFile));
    oldFile[0] = 'G' | 0x80; oldFile[1] = 'E';
    oldFile[2] = 'O' | 0x80; oldFile[3] = 'S';
    Set16(oldFile + 4, 1);			/* GFTO_VM */
    Set16(oldFile + 6, 0);			/* flags */
    Set16(oldFile + 8, 1); Set16(oldFile + 10, 2);	/* release 1.2.3.4 */
    Set16(oldFile + 12, 3); Set16(oldFile + 14, 4);
    Set16(oldFile + 16, 1); Set16(oldFile + 18, 5);	/* protocol 1.5 */
    memcpy(oldFile + 20, "TEST", 4); Set16(oldFile + 24, 7);
    memcpy(oldFile + 26, "TCRE", 4); Set16(oldFile + 30, 9);
    strcpy((char *) oldFile + 32, "Old VM Test");
    strcpy((char *) oldFile + 68, "old notes");
    Set16(oldFile + 200, 0xadeb);		/* VMFHO_signature */
    Set16(oldFile + 202, OLD_HDR_SIZE);
    Set32(oldFile + 204, OLD_HDR_POS);
    memcpy(oldFile + 208, "block A data....", 16);
    /* block B: an empty DBMapBlock (DBMB_vmemHandle: itself) */
    Set16(oldFile + 224, BLOCK_B);

    Set16(h + 0, 0xfb);				/* VMHO_headerSig */
    Set16(h + 6, FREE_C);			/* unassignedPtr */
    Set16(h + 8, 0x50);				/* lastHandle */
    Set16(h + 12, 1);				/* numUnassigned */
    Set16(h + 14, 3);				/* numUsed */
    Set16(h + 20, BLOCK_A);			/* mapBlock */
    Set16(h + 22, 70);				/* compactionThreshold */
    Set32(h + 24, OLD_HDR_SIZE + 32);		/* usedSize */
    h[28] = 0x20 | 0x10;		/* VMAO_OBJECT_RELOC, _PRESERVE_HANDLES */
    /* the header's own entry */
    h[0x20 + 2] = 0xff;
    Set16(h + 0x20 + 6, OLD_HDR_SIZE);
    Set32(h + 0x20 + 8, OLD_HDR_POS);
    /* block A */
    h[BLOCK_A + 2] = 0xff;
    Set16(h + BLOCK_A + 4, 0x4242);
    Set16(h + BLOCK_A + 6, 16);
    Set32(h + BLOCK_A + 8, 208);
    /* block B, the DB map */
    h[BLOCK_B + 2] = 0xff;
    Set16(h + BLOCK_B + 4, 0x1111);		/* DB_OLD_MAP_ID */
    Set16(h + BLOCK_B + 6, 16);
    Set32(h + BLOCK_B + 8, 224);
    /* C free and unassigned: all 0 */
}

/* the bytes of a (data of a) file */
static word ReadAll(const char *name, unsigned char *buf, word size)
{
    FileHandle f = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    word n;

    if (!f)
	return 0;
    n = FileRead(f, buf, size, FALSE);
    FileClose(f, FALSE);
    return n;
}

static void StepSynthetic(void)
{
    word type = 0, e;
    GeodeToken tok;
    ProtocolNumber pn;
    ReleaseNumber rn;
    char notes[GFH_USER_NOTES_BUFFER_SIZE];
    VMFileHandle vm;
    VMInfoStruct info;
    unsigned char data[400];
    byte *p;
    MemHandle mh;

    MakeOldFile();
    Put("DOCUMENT/OLDTEST.000", oldFile, sizeof(oldFile));
    FileSetStandardPath(SP_DOCUMENT);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_FILE_TYPE, &type, 2)
	  == 0 && type == GFT_OLD_VM);
    CHECK(FileSetAttributes("Old VM Test", FA_RDONLY) == 0);

    e = convertVMFile("Old VM Test", 0);
    CHECK(e == 0);
    if (e)
	printf("ConvertVMFile: error %u\n", e);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_FILE_TYPE, &type, 2)
	  == 0 && type == GFT_VM);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_TOKEN, &tok,
				   sizeof(tok)) == 0 &&
	  !memcmp(tok.GT_chars, "TEST", 4) && tok.GT_manufID == 7);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_CREATOR, &tok,
				   sizeof(tok)) == 0 &&
	  !memcmp(tok.GT_chars, "TCRE", 4) && tok.GT_manufID == 9);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_PROTOCOL, &pn,
				   sizeof(pn)) == 0 &&
	  pn.PN_major == 1 && pn.PN_minor == 5);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_RELEASE, &rn,
				   sizeof(rn)) == 0 &&
	  rn.RN_major == 1 && rn.RN_minor == 2 && rn.RN_change == 3 &&
	  rn.RN_engineering == 4);
    CHECK(FileGetPathExtAttributes("Old VM Test", FEA_USER_NOTES, notes,
				   sizeof(notes)) == 0 &&
	  !strcmp(notes, "old notes"));
    /* no file of the old name, nor a temporary one, is left */
    CHECK(FileGetAttributes("OLDTEST.000") == 0 &&
	  ThreadGetError() == ERROR_FILE_NOT_FOUND);

    /* the data: VMFileHeader, the blocks moved down by 184 */
    CHECK(ReadAll("Old VM Test", data, sizeof(data)) == 24 + 32 + 80);
    CHECK(data[0] == 0xeb && data[1] == 0xad && data[2] == OLD_HDR_SIZE &&
	  data[4] == 56 && data[5] == 0);
    CHECK(!memcmp(data + 24, "block A data....", 16) &&
	  data[40] == BLOCK_B && data[41] == 0);
    p = data + 56;
    CHECK(p[30] == BLOCK_B && p[31] == 0);		/* VMH_dbMapBlock */
    CHECK(p[28] == 0x01);		/* VMA_SINGLE_THREAD_ACCESS only */
    CHECK(p[0x20 + 8] == 56);				/* header's pos */
    CHECK(p[BLOCK_A + 8] == 24 && p[BLOCK_A + 3] == 0x04);
    CHECK(p[BLOCK_B + 8] == 40 && p[BLOCK_B + 3] == 0x04 &&
	  p[BLOCK_B + 4] == (DB_MAP_ID & 0xff) &&
	  p[BLOCK_B + 5] == (DB_MAP_ID >> 8));
    CHECK(p[FREE_C + 8] == 0 && p[FREE_C + 3] == 0);

    /* and the kernel opens it */
    vm = VMOpen("Old VM Test", VMAF_FORCE_READ_WRITE, VMO_OPEN, 0);
    CHECK(vm != 0);
    if (!vm) {
	printf("VMOpen: error %u\n", ThreadGetError());
	return;
    }
    CHECK(VMGetMapBlock(vm) == BLOCK_A);
    CHECK(VMInfo(vm, BLOCK_B, &info) && info.userId == DB_MAP_ID);
    CHECK(VMInfo(vm, BLOCK_A, &info) && info.userId == 0x4242);
    CHECK(!VMInfo(vm, FREE_C, NULL));
    p = VMLock(vm, BLOCK_A, &mh);
    CHECK(p && !memcmp(p, "block A data....", 16));
    if (p)
	VMUnlock(mh);

    /* step 3: the used blocks listed, and freed by the list */
    mh = getBlockList(vm);
    p = MemLock(mh);
    CHECK(((VMBlockHandle *) p)[0] == BLOCK_A &&
	  ((VMBlockHandle *) p)[1] == BLOCK_B &&
	  ((VMBlockHandle *) p)[2] == 0);
    MemUnlock(mh);
    deleteViaBlockList(vm, mh);
    CHECK(!VMInfo(vm, BLOCK_A, NULL) && !VMInfo(vm, BLOCK_B, NULL));
    VMClose(vm, FALSE);

    /* step 2: a 2.0 file is refused and kept */
    CHECK(ReadAll("Old VM Test", data, sizeof(data)) > 0);
    {
	unsigned char again[400];
	word n = ReadAll("Old VM Test", again, sizeof(again));

	/* (shorter than an old header: a short read, as on DOS16; a
	 * longer one has the wrong signature) */
	e = convertVMFile("Old VM Test", 0);
	CHECK(e == ERROR_SHORT_READ_WRITE || e == ERROR_FILE_FORMAT_MISMATCH);
	CHECK(ReadAll("Old VM Test", data, sizeof(data)) == n &&
	      !memcmp(data, again, n));
    }
    CHECK(FileDelete("Old VM Test") == 0);
}

/* a host directory and all in it removed */
static void RemoveTree(const char *path)
{
    ghal_dir *d;
    char entry[256], sub[600];
    ghal_fs_info info;

    if (ghal_fs_opendir(path, &d) != GHAL_OK)
	return;
    while (ghal_fs_readdir(d, entry, sizeof(entry), NULL) == GHAL_OK) {
	if (!strcmp(entry, ".") || !strcmp(entry, ".."))
	    continue;
	snprintf(sub, sizeof(sub), "%s%c%s", path, sep, entry);
	if (ghal_fs_stat(sub, &info) == GHAL_OK &&
	    (info.attrs & GHAL_FS_ATTR_DIR))
	    RemoveTree(sub);
	else
	    ghal_fs_delete(sub);
    }
    ghal_fs_closedir(d);
    ghal_fs_rmdir(path);
}

static int copied, converted, opened;

/* the files of host directory dir copied to rel (under the top), its
 * subdirectories likewise; then the 1.X VM files in rel converted and
 * opened as VM files */
static void ConvertRealDir(const char *dir, const char *rel)
{
    static unsigned char buf[0x40000];
    char path[600], sub[600], name[FILE_LONGNAME_BUFFER_SIZE];
    char entry[256];
    ghal_dir *d;
    ghal_file *f;
    ghal_fs_info info;
    size_t n;
    FileEnumParams params;
    FileExtAttrDesc ret[3];
    MemHandle list;
    word count, noFit, i;
    struct { FileLongName n; word type; } *e;

    if (ghal_fs_opendir(dir, &d) != GHAL_OK)
	return;
    Put(rel, NULL, 0);
    while (ghal_fs_readdir(d, entry, sizeof(entry), NULL) == GHAL_OK) {
	if (entry[0] == '.')
	    continue;
	snprintf(path, sizeof(path), "%s/%s", dir, entry);
	snprintf(sub, sizeof(sub), "%s/%s", rel, entry);
	if (ghal_fs_stat(path, &info) != GHAL_OK)
	    continue;
	if (info.attrs & GHAL_FS_ATTR_DIR) {
	    ConvertRealDir(path, sub);
	    continue;
	}
	if (info.size > sizeof(buf) ||
	    ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	    continue;
	n = 0;
	ghal_fs_read(f, buf, (size_t) info.size, &n);
	ghal_fs_close(f);
	Put(sub, buf, (unsigned long) n);
	copied++;
    }
    ghal_fs_closedir(d);

    /* the 1.X VM files there, by their GEOS names */
    snprintf(path, sizeof(path), "%s", rel + strlen("DOCUMENT"));
    for (i = 0; path[i]; i++)
	if (path[i] == '/')
	    path[i] = '\\';
    CHECK(FileSetCurrentPath((DiskHandle) SP_DOCUMENT, path) != 0);
    memset(ret, 0, sizeof(ret));
    ret[0].FEAD_attr = FEA_NAME;
    ret[0].FEAD_value = (void *) 0;
    ret[0].FEAD_size = sizeof(FileLongName);
    ret[1].FEAD_attr = FEA_FILE_TYPE;
    ret[1].FEAD_value = (void *) sizeof(FileLongName);
    ret[1].FEAD_size = sizeof(word);
    ret[2].FEAD_attr = FEA_END_OF_LIST;
    memset(&params, 0, sizeof(params));
    params.FEP_searchFlags = FESF_NON_GEOS | FESF_GEOS_NON_EXECS;
    params.FEP_returnAttrs = ret;
    params.FEP_returnSize = sizeof(*e);
    params.FEP_bufSize = FE_BUFSIZE_UNLIMITED;
    list = 0;
    count = FileEnum(&params, &list, &noFit);
    e = list ? MemLock(list) : NULL;
    for (i = 0; e && i < count; i++) {
	VMFileHandle vm;
	word err;

	if (e[i].type != GFT_OLD_VM)
	    continue;
	strcpy(name, e[i].n);
	err = convertVMFile(name, 0);
	CHECK(err == 0);
	if (err) {
	    printf("  %s: error %u\n", name, err);
	    continue;
	}
	converted++;
	vm = VMOpen(name, VMAF_FORCE_READ_WRITE, VMO_OPEN, 0);
	CHECK(vm != 0);
	if (!vm) {
	    printf("  %s: VMOpen error %u\n", name, ThreadGetError());
	    continue;
	}
	CHECK(VMGetMapBlock(vm) != 0);
	opened++;
	VMClose(vm, FALSE);
    }
    if (list)
	MemFree(list);
}

/* step 4: the real 1.X documents of $GEOS12_DOCS */
static void StepReal(void)
{
    const char *dir = getenv("GEOS12_DOCS");
    char def[300];
    ghal_fs_info info;

    if (!dir) {
	const char *home = getenv("HOME");
	snprintf(def, sizeof(def), "%s/mars/.tmptest/geos12/inst/GEOWORKS/"
		 "DOCUMENT", home ? home : "");
	dir = def;
    }
    if (ghal_fs_stat(dir, &info) != GHAL_OK) {
	printf("step 4: no 1.X documents (%s), skipped\n", dir);
	return;
    }
    ConvertRealDir(dir, "DOCUMENT/REAL");
    printf("step 4: %d files, %d converted, %d opened\n", copied, converted,
	   opened);
    CHECK(converted > 0 && opened == converted);
    FileSetStandardPath(SP_TOP);
}

int main(int argc, char **argv)
{
    GeodeHandle lib, mdrv;
    GeodeLoadError e;
    char *slash;

    setvbuf(stdout, NULL, _IONBF, 0);
    (void) argc;
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GSPCVT");
    } else
	strcpy(top, "GSPCVT");
    /* nothing of an earlier run */
    RemoveTree(top);
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("DOCUMENT", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    kernelCurrentGeode = GEODE;
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("spline", spline_geode, spline_geode_size);
    GeodeRegisterImage("bitmap", bitmap_geode, bitmap_geode_size);
    GeodeRegisterImage("grobj", grobj_geode, grobj_geode_size);
    GeodeRegisterImage("convert", convert_geode, convert_geode_size);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    lib = GeodeUseLibrary("convert", 1, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("GeodeUseLibrary error %d\n", (int) e);
	return 1;
    }
    convertVMFile = (ConvertVMFileFunc *) ProcGetLibraryEntry(lib, 0);
    getBlockList = (ConvertGetVMBlockListFunc *) ProcGetLibraryEntry(lib, 3);
    deleteViaBlockList = (ConvertDeleteViaBlockListFunc *)
	ProcGetLibraryEntry(lib, 4);

    StepSynthetic();
    StepReal();

    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
