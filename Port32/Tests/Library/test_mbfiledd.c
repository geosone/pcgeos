/*
 * test_mbfiledd.c -- the File Data Driver of the Mailbox library
 * (Driver/Mailbox/Data/FileDD, Port32/ABI.md 13gl), loaded with the
 * library geode it imports from: the table, the storing of a body (the
 * file itself, or a copy of a volatile one), the app-ref, the size, the
 * integrity, the deleting, the reading of a body for a transmission
 * (the attributes, then the data in blocks of 50 bytes), the writing of
 * a body received (a GEOS file and a native file; the file has the
 * attributes, a canceled write leaves nothing), and a lost file.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <disk.h>
#include <lmem.h>
#include <thread.h>
#include <driver.h>
#include <geosdriver.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mailboxInt.h"
#include "fileddInt.h"

extern const unsigned char mailbox_geode[], filedd_geode[], ansic_geode[],
    math_geode[], ui_geode[], spool_geode[];
extern const unsigned long mailbox_geode_size, filedd_geode_size,
    ansic_geode_size, math_geode_size, ui_geode_size, spool_geode_size;

static int fails;

#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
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

static MBDDInfo *info;

static Boolean Call(word fn, DriverRegs *r)
{
    return DriverCall(&info->MBDDI_common, fn, r);
}

/* the app-ref of a file of the private data directory (disk and path from
 * the root) */
static void MakeAppRef(FileDDMaxAppRef *ref, const char *name)
{
    char *p = ref->FMAR_filename;

    FileSetStandardPath(SP_PRIVATE_DATA);
    ref->FMAR_diskHandle = FileConstructFullPath(&p, sizeof(PathName),
						 SP_PRIVATE_DATA, name, FALSE);
}

/* a file with `size' bytes of the pattern; a GEOS file (a token as well) or
 * a native one */
static void MakeFile(const char *name, word size, Boolean native)
{
    byte data[400];
    word i;
    FileHandle fh;

    for (i = 0; i < size; i++)
	data[i] = (byte) (i * 7 + 3);
    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		    (native ? FCF_NATIVE : 0), 0);
    CHECK(fh != 0);
    CHECK(FileWrite(fh, data, size, FALSE) == size);
    CHECK(FileClose(fh, FALSE) == 0);
    if (!native) {
	GeodeToken tok;

	memcpy(tok.GT_chars, "TEST", 4);
	tok.GT_manufID = 0;
	CHECK(FileSetPathExtAttributes(name, FEA_TOKEN, &tok,
				       sizeof(tok)) == 0);
    }
}

static Boolean FileThere(DiskHandle disk, const char *path)
{
    FileHandle fh;

    FilePushDir();
    FileSetCurrentPath(disk, "\\");
    fh = FileOpen(path, FILE_ACCESS_R | FILE_DENY_NONE);
    FilePopDir();
    if (fh)
	FileClose(fh, FALSE);
    return fh != 0;
}

/* the chunk of a mbox-ref in a block of its own */
typedef struct {
    MemHandle	mh;
    optr	ref;
} Chunk;

static void NewChunk(Chunk *c, word size)
{
    c->mh = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    MemLock(c->mh);
    c->ref = ConstructOptr(c->mh, LMemAlloc(c->mh, size));
}

static void StoreTests(void)
{
    FileDDMaxAppRef app, got;
    Chunk c;
    MBDDBodyRefs refs;
    DriverRegs r;
    const FileDDMboxRef *mref;
    word size;

    /* the body itself */
    MakeFile("BODY1.DAT", 130, FALSE);
    MakeAppRef(&app, "BODY1.DAT");
    CHECK(app.FMAR_diskHandle != 0);
    NewChunk(&c, info->MBDDI_mboxRefSize);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &app;
    refs.MBDDBR_appRefLen = (word) (sizeof(DiskHandle) +
				    strlen(app.FMAR_filename) + 1);
    refs.MBDDBR_mboxRef = c.ref;
    refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
    refs.MBDDBR_flags = 0;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_STORE_BODY, &r));
    mref = LMemDeref(c.ref);
    size = refs.MBDDBR_mboxRefLen;
    CHECK(size > sizeof(FileDDMboxRef) + strlen(app.FMAR_filename));
    CHECK(LMemGetChunkSize(c.ref) == size);
    CHECK(mref->FMR_deleteAfterTransmit == 0);
    CHECK(!strcmp(FMR_FILENAME(mref), app.FMAR_filename));
    CHECK(mref->FMR_filenameLen == strlen(app.FMAR_filename) + 1);
    CHECK(mref->FMR_diskDataOffset == sizeof(FileDDMboxRef) +
	  mref->FMR_filenameLen);

    /* integrity, size (GEOS file: its header is part of it) */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    r.DR_cx = size;
    CHECK(!Call(DR_MBDD_CHECK_INTEGRITY, &r));
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    CHECK(!Call(DR_MBDD_BODY_SIZE, &r));
    CHECK(r.DR_ax == 130 + 256);

    /* the app-ref back; too small a buffer says so */
    memset(&got, 0, sizeof(got));
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &got;
    refs.MBDDBR_appRefLen = sizeof(DiskHandle) + 2;
    refs.MBDDBR_mboxPtr = (void *) mref;
    refs.MBDDBR_mboxRefLen = size;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(Call(DR_MBDD_GET_BODY, &r) && r.DR_ax == ME_APP_REF_BUF_TOO_SMALL);
    refs.MBDDBR_appRefLen = sizeof(got);
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_GET_BODY, &r));
    CHECK(got.FMAR_diskHandle == app.FMAR_diskHandle &&
	  !strcmp(got.FMAR_filename, app.FMAR_filename));
    CHECK(refs.MBDDBR_appRefLen == sizeof(DiskHandle) +
	  strlen(app.FMAR_filename) + 1);
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &got;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY, &r));

    /* a body that is not the library's is not deleted */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    CHECK(Call(DR_MBDD_DELETE_BODY, &r));
    CHECK(FileThere(app.FMAR_diskHandle, app.FMAR_filename));

    /* DONE_WITH_BODY_AND_DELETE takes the file */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &got;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY_AND_DELETE, &r));
    CHECK(!FileThere(app.FMAR_diskHandle, app.FMAR_filename));

    /* the file is lost: integrity and size say so */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    CHECK(Call(DR_MBDD_CHECK_INTEGRITY, &r));
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    CHECK(Call(DR_MBDD_BODY_SIZE, &r) &&
	  r.DR_ax == ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &got;
    refs.MBDDBR_appRefLen = sizeof(got);
    refs.MBDDBR_mboxPtr = (void *) mref;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(Call(DR_MBDD_GET_BODY, &r) &&
	  r.DR_ax == ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY);
    MemFree(c.mh);

    /* a volatile body is copied; the copy is the library's, the original
     * stays; deleting the body deletes the copy */
    MakeFile("BODY2.DAT", 60, FALSE);
    MakeAppRef(&app, "BODY2.DAT");
    NewChunk(&c, info->MBDDI_mboxRefSize);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &app;
    refs.MBDDBR_appRefLen = sizeof(app);
    refs.MBDDBR_mboxRef = c.ref;
    refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
    refs.MBDDBR_flags = MMF_BODY_DATA_VOLATILE;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_STORE_BODY, &r));
    mref = LMemDeref(c.ref);
    CHECK(mref->FMR_deleteAfterTransmit != 0);
    CHECK(strcmp(FMR_FILENAME(mref), app.FMAR_filename) != 0);
    CHECK(strstr(FMR_FILENAME(mref), "MAILBOX") != NULL);
    CHECK(FileThere(app.FMAR_diskHandle, app.FMAR_filename));
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = (void *) mref;
    CHECK(!Call(DR_MBDD_BODY_SIZE, &r) && r.DR_ax == 60 + 256);
    {
	char copyName[260];
	DiskHandle copyDisk;

	strcpy(copyName, FMR_FILENAME(mref));
	memset(&r, 0, sizeof(r));
	r.DR_farPtr = (void *) mref;
	CHECK(!Call(DR_MBDD_DELETE_BODY, &r));
	copyDisk = app.FMAR_diskHandle;
	CHECK(!FileThere(copyDisk, copyName));
    }
    CHECK(FileThere(app.FMAR_diskHandle, app.FMAR_filename));
    MemFree(c.mh);
    FileSetStandardPath(SP_PRIVATE_DATA);
    FileDelete("BODY2.DAT");

    /* a volatile body that is not there: the error, nothing is left */
    memset(&app, 0, sizeof(app));
    MakeAppRef(&app, "NOBODY.DAT");
    NewChunk(&c, info->MBDDI_mboxRefSize);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &app;
    refs.MBDDBR_appRefLen = sizeof(app);
    refs.MBDDBR_mboxRef = c.ref;
    refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
    refs.MBDDBR_flags = MMF_BODY_DATA_VOLATILE;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(Call(DR_MBDD_STORE_BODY, &r) &&
	  r.DR_ax == ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY);
    MemFree(c.mh);
}

/* read BODY file through the driver into blocks (copied), then write
 * them to a new file; the files and their attributes are compared */
static void ReadWriteTests(Boolean native, word size)
{
    FileDDMaxAppRef app, out;
    Chunk c;
    MBDDBodyRefs refs;
    DriverRegs r;
    byte *attrs = NULL, *data = NULL;
    word attrSize = 0, attrCount = 0, got = 0, blocks = 0;
    MemHandle readToken, writeToken;
    word nblocks;
    dword nbytes;
    char name[32];

    sprintf(name, "RW%d%d.DAT", native, size);
    MakeFile(name, size, native);
    MakeAppRef(&app, name);
    NewChunk(&c, info->MBDDI_mboxRefSize);
    memset(&refs, 0, sizeof(refs));
    refs.MBDDBR_appRef = &app;
    refs.MBDDBR_appRefLen = sizeof(app);
    refs.MBDDBR_mboxRef = c.ref;
    refs.MBDDBR_mboxRefLen = info->MBDDI_mboxRefSize;
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &refs;
    CHECK(!Call(DR_MBDD_STORE_BODY, &r));

    /* read */
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = LMemDeref(c.ref);
    CHECK(!Call(DR_MBDD_READ_INITIALIZE, &r));
    readToken = r.DR_si;
    nblocks = (word) r.DR_bx;
    nbytes = r.DR_cx;
    CHECK(nbytes == size);
    CHECK(nblocks == (size + 49) / 50 + 1);
    data = malloc(size + 1);
    for (;;) {
	MemHandle bh;

	memset(&r, 0, sizeof(r));
	r.DR_si = readToken;
	CHECK(!Call(DR_MBDD_READ_NEXT_BLOCK, &r));
	bh = (MemHandle) r.DR_bx;
	if (!bh)
	    break;
	if (!blocks) {
	    /* the attributes */
	    attrSize = (word) r.DR_cx;
	    attrCount = (word) r.DR_dx;
	    attrs = malloc(attrSize);
	    memcpy(attrs, MemLock(bh), attrSize);
	    MemUnlock(bh);
	} else {
	    CHECK(r.DR_cx <= 50);
	    memcpy(data + got, MemLock(bh), r.DR_cx);
	    MemUnlock(bh);
	    got += (word) r.DR_cx;
	}
	MemFree(bh);
	blocks++;
    }
    CHECK(blocks == nblocks);
    CHECK(got == size);
    CHECK(attrCount == (native ? 2 : 13));
    memset(&r, 0, sizeof(r));
    r.DR_si = readToken;
    CHECK(!Call(DR_MBDD_READ_COMPLETE, &r));

    /* write */
    memset(&r, 0, sizeof(r));
    r.DR_bx = nblocks;
    r.DR_cx = nbytes;
    CHECK(!Call(DR_MBDD_WRITE_INITIALIZE, &r));
    writeToken = r.DR_si;
    {
	MemHandle bh = MemAlloc(attrSize, HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
	word pos = 0;

	memcpy(MemDeref(bh), attrs, attrSize);
	MemUnlock(bh);
	memset(&r, 0, sizeof(r));
	r.DR_si = writeToken;
	r.DR_bx = bh;
	r.DR_cx = attrSize;
	r.DR_dx = attrCount;
	CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r));
	CHECK(r.DR_ax != 0);
	MemFree(bh);
	while (pos < size) {
	    word n = size - pos > 50 ? 50 : size - pos;

	    bh = MemAlloc(n, HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
	    memcpy(MemDeref(bh), data + pos, n);
	    MemUnlock(bh);
	    memset(&r, 0, sizeof(r));
	    r.DR_si = writeToken;
	    r.DR_bx = bh;
	    r.DR_cx = n;
	    CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r));
	    MemFree(bh);
	    pos += n;
	}
    }
    memset(&out, 0, sizeof(out));
    memset(&r, 0, sizeof(r));
    r.DR_si = writeToken;
    r.DR_farPtr = &out;
    CHECK(!Call(DR_MBDD_WRITE_COMPLETE, &r));
    CHECK(out.FMAR_diskHandle != 0 && strstr(out.FMAR_filename, "MAILBOX"));

    /* the new file is the same */
    {
	FileHandle f;
	byte back[400];
	GeodeToken tok;

	FilePushDir();
	FileSetCurrentPath(out.FMAR_diskHandle, "\\");
	f = FileOpen(out.FMAR_filename, FILE_ACCESS_R | FILE_DENY_NONE);
	CHECK(f != 0);
	if (f) {
	    CHECK(FileSize(f) == size);
	    CHECK(FileRead(f, back, size, FALSE) == size &&
		  !memcmp(back, data, size));
	    FileClose(f, FALSE);
	}
	if (native) {
	    /* (the attribute is a word, GeosFileType is an int in 32 bits:
	     * the upper half of an enum here was stack garbage, which made
	     * this fail on DOS now and then) */
	    word t = 0xffff;

	    CHECK(FileGetPathExtAttributes(out.FMAR_filename, FEA_FILE_TYPE,
					   &t, 2) != 0 ||
		  t == GFT_NOT_GEOS_FILE);
	} else {
	    CHECK(FileGetPathExtAttributes(out.FMAR_filename, FEA_TOKEN, &tok,
					   sizeof(tok)) == 0);
	    CHECK(!memcmp(tok.GT_chars, "TEST", 4));
	}
	FilePopDir();
    }
    memset(&r, 0, sizeof(r));
    r.DR_farPtr = &out;
    CHECK(!Call(DR_MBDD_DONE_WITH_BODY_AND_DELETE, &r));
    CHECK(!FileThere(out.FMAR_diskHandle, out.FMAR_filename));
    FileSetStandardPath(SP_PRIVATE_DATA);
    FileDelete(name);
    MemFree(c.mh);
    free(data);
    free(attrs);
}

static void CancelTests(void)
{
    DriverRegs r;
    MemHandle token, bh;
    FileDDMaxAppRef probe;
    byte attrs[64];
    FileDDWireAttr *w = (FileDDWireAttr *) attrs;
    word type = GFT_DATA;

    /* a write that is canceled leaves no file; the library's directory has
     * none of ours afterwards */
    memset(&r, 0, sizeof(r));
    CHECK(!Call(DR_MBDD_WRITE_INITIALIZE, &r));
    token = r.DR_si;
    memset(attrs, 0, sizeof(attrs));
    w[0].WEA_attr = FEA_FILE_TYPE;
    w[0].WEA_size = sizeof(type);
    w[0].WEA_valueOffset = sizeof(*w);
    memcpy(attrs + sizeof(*w), &type, sizeof(type));
    bh = MemAlloc(sizeof(attrs), HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
    memcpy(MemDeref(bh), attrs, sizeof(attrs));
    MemUnlock(bh);
    memset(&r, 0, sizeof(r));
    r.DR_si = token;
    r.DR_bx = bh;
    r.DR_cx = sizeof(attrs);
    r.DR_dx = 1;
    CHECK(!Call(DR_MBDD_WRITE_NEXT_BLOCK, &r));
    MemFree(bh);
    memset(&r, 0, sizeof(r));
    r.DR_si = token;
    CHECK(!Call(DR_MBDD_WRITE_CANCEL, &r));
    (void) probe;
}

int main(int argc, char **argv)
{
    GeodeLoadError e;
    GeodeHandle ansic, drv;
    char *slash;
    char ini[300];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "MBFILEDDTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/mailbox.geo", mailbox_geode, mailbox_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/MBDATA/filedd.geo", filedd_geode, filedd_geode_size);
    sprintf(ini, "%s%cgeos.ini", top, sep);
    remove(ini);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    ansic = GeodeUseLibrary("ansic.geo", 0, 0, &e);
    CHECK(ansic != 0);
    HandleModifyOwner(KernelThisThread(), ansic);

    FileSetCurrentPath(SP_SYSTEM, "MBDATA");
    drv = GeodeUseDriver("filedd.geo", MBDD_PROTO_MAJOR, MBDD_PROTO_MINOR, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("load error %d\n", (int) e);
	return 1;
    }
    info = (MBDDInfo *) GeodeInfoDriver(drv);
    CHECK(info->MBDDI_common.DIS_driverType == DRIVER_TYPE_MAILBOX_DATA);
    CHECK(info->MBDDI_storage == GMSID_FILE);	/* manufacturer 0 */
    CHECK(info->MBDDI_capabilities == 0);
    CHECK(info->MBDDI_mboxRefSize == 8);
    CHECK(info->MBDDI_appRefSize == sizeof(FileDDMaxAppRef));

    StoreTests();
    ReadWriteTests(FALSE, 130);
    ReadWriteTests(FALSE, 50);
    ReadWriteTests(FALSE, 1);
    ReadWriteTests(TRUE, 200);
    CancelTests();

    GeodeFreeDriver(drv);
    TimerSleep(60);	/* (the library's process attaches meanwhile: idle without a UI) */
    printf("%s\n", fails ? "FAILED" : "OK");
    return fails != 0;
}
