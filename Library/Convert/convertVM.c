/***********************************************************************
 * convertVM.c -- convertVM.asm in C: a 1.X VM file converted to a 2.0
 * VM file in place.
 *
 * A 1.X VM file is a VMFileHeaderOld (a GeosFileHeaderOld with the VM
 * signature, header size and header position after it) followed by the
 * blocks and the VM header.  The 2.0 file is a GEOS file whose
 * attributes are taken from the old header, a VMFileHeader at the start
 * of its data, then the same bytes, every file position moved down by
 * CVM_POS_ADJUST.  The VM header keeps its layout (VMHO_mapExtra
 * becomes VMH_dbMapBlock); the DB block ids change.  Port32 VM files
 * have the DOS16 layout on every host (Port32/ABI.md 13b), so the bytes
 * are moved as they are; the fields are read and written little endian.
 ***********************************************************************/
#include "convertInt.h"
#include <file.h>
#include <fileEnum.h>
#include <geode.h>
#include <heap.h>
#include <string.h>

/* GeosFileHeaderOld (Include/Internal/fileStr.def) */
#define GFHO_SIGNATURE		0
#define GFHO_TYPE		4
#define GFHO_FLAGS		6
#define GFHO_RELEASE		8
#define GFHO_PROTOCOL		16
#define GFHO_TOKEN		20
#define GFHO_CREATOR		26
#define GFHO_LONG_NAME		32
#define GFHO_USER_NOTES		68
#define GFHO_SIZE		200	/* with GFHO_reserved (32) */
#define GFHO_SIG_1_2		(('G' | 0x80) | ('E' << 8))
#define GFHO_SIG_3_4		(('O' | 0x80) | ('S' << 8))
#define GFTO_VM			1

/* VMFileHeaderOld (convertConstant.def) */
#define VMFHO_SIGNATURE		(GFHO_SIZE + 0)
#define VMFHO_HEADER_SIZE	(GFHO_SIZE + 2)
#define VMFHO_HEADER_POS	(GFHO_SIZE + 4)
#define VMFHO_SIZE		(GFHO_SIZE + 8)

/* VMFileHeader */
#define VMFH_SIGNATURE		0
#define VMFH_HEADER_SIZE	2
#define VMFH_HEADER_POS		4
#define VMFH_SIZE		24
#define VM_FILE_SIG		0xadeb

/* VMHeader / VMHeaderOld: the same layout */
#define VMH_LAST_HANDLE		8
#define VMH_ATTRIBUTES		28
#define VMH_DB_MAP_BLOCK	30	/* VMHO_mapExtra */
#define VMH_BLOCK_TABLE		32

/* VMBlockHandle */
#define VMBH_SIZE		12
#define VMBH_SIG		2
#define VMBH_FLAGS		3
#define VMBH_UID		4
#define VMBH_FILE_POS		8
#define VM_IN_USE_BIT		0x01
#define VMBF_PRESERVE_HANDLE	0x04

/* VMAttributesOld, a record of 7 bits (the first field is bit 6):
 * VMAO_PRESERVE_HANDLES; VMAO_OBJECT_RELOC is where 2.0 has
 * VMA_OBJECT_RELOC */
#define VMAO_PRESERVE_HANDLES	0x10

#define DB_OLD_MAP_ID		0x1111
#define DB_OLD_GROUP_ID		0x2222
#define DB_OLD_ITEM_BLOCK_ID	0x3333

/* the amount by which every file position moves */
#define CVM_POS_ADJUST		(VMFHO_SIZE - VMFH_SIZE)
/* the bytes moved at a time (FileRead and FileWrite take a word) */
#define CVM_FILE_BUF_SIZE	0x8000

typedef struct {
    const char	*fileName;	/* name of the file being converted */
    FileHandle	sourceFile;
    FileHandle	destFile;
    MemHandle	destNameH;	/* holds the temporary file's name */
    char	*destName;
    word	headerSize;	/* size of the VMHeaderOld */
    dword	headerPos;	/* its position in the source file */
    const char	*finalComp;	/* the final component of fileName */
} ConvertVMFrame;

static word Get16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static dword Get32(const byte *p)
{
    return (dword) Get16(p) | ((dword) Get16(p + 2) << 16);
}

static void Set16(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

static void Set32(byte *p, dword v)
{
    Set16(p, (word) v);
    Set16(p + 2, (word) (v >> 16));
}

/***********************************************************************
 *		ConvertVMCloseFilesOnError
 ***********************************************************************
 * Both files closed, the destination deleted and its name freed.
 */
static void ConvertVMCloseFilesOnError(ConvertVMFrame *f)
{
    FileClose(f->destFile, FALSE);
    FileDelete(f->destName);
    MemFree(f->destNameH);
    FileClose(f->sourceFile, FALSE);
}

/***********************************************************************
 *		ConvertVMCreateDest
 ***********************************************************************
 * The temporary destination file, created in the directory of the
 * source.  0 and f->destFile, or the error (the source closed).
 */
static word ConvertVMCreateDest(ConvertVMFrame *f)
{
    const char *s;
    size_t n;
    FileHandle fh;
    word e;

    /* the boundary between the leading components and the final one */
    f->finalComp = f->fileName;
    for (s = f->fileName; *s; s++)
	if (*s == '\\')
	    f->finalComp = s;
    n = (size_t) (f->finalComp - f->fileName);

    /* the directory, and room for what FileCreateTempFile adds (14) */
    f->destNameH = MemAlloc((n ? n : 1) + 14 + 1, HF_DYNAMIC,
			     HAF_STANDARD_LOCK);
    if (!f->destNameH) {
	FileClose(f->sourceFile, FALSE);
	return ERROR_INSUFFICIENT_MEMORY;
    }
    f->destName = MemDeref(f->destNameH);
    if (n)
	memcpy(f->destName, f->fileName, n);
    else
	f->destName[n++] = '.';
    f->destName[n] = 0;

    /* a GEOS file, read/write, exclusive */
    fh = FileCreateTempFile(f->destName, FILE_DENY_RW | FILE_ACCESS_RW,
			    FILE_ATTR_NORMAL);
    if (!fh) {
	e = ThreadGetError();
	FileClose(f->sourceFile, FALSE);
	MemFree(f->destNameH);
	return e;
    }
    f->destFile = fh;
    return 0;
}

/***********************************************************************
 *		ConvertVMCopyFileHeader
 ***********************************************************************
 * The attributes of the destination set from the old file header and
 * the 2.0 VMFileHeader written; f->headerPos and f->headerSize set.
 * 0, or the error (everything closed and the destination deleted).
 */
static word ConvertVMCopyFileHeader(ConvertVMFrame *f)
{
    byte hdr[VMFHO_SIZE], vfh[VMFH_SIZE];
    word type, flags, e;
    ReleaseNumber release;
    ProtocolNumber protocol;
    GeodeToken token, creator;
    char notes[GFH_USER_NOTES_BUFFER_SIZE];
    FileExtAttrDesc attrs[7];

    if (FileRead(f->sourceFile, hdr, VMFHO_SIZE, FALSE) != VMFHO_SIZE) {
	e = ThreadGetError();
	if (!e)
	    e = ERROR_SHORT_READ_WRITE;
	goto error;
    }

    /* only a 1.X VM file (one copied in again after it was converted
     * keeps its name, so a 2.0 file may well come here) */
    e = ERROR_FILE_FORMAT_MISMATCH;
    if (Get16(hdr + GFHO_SIGNATURE) != GFHO_SIG_1_2 ||
	Get16(hdr + GFHO_SIGNATURE + 2) != GFHO_SIG_3_4 ||
	Get16(hdr + GFHO_TYPE) != GFTO_VM)
	goto error;

    /* the attributes of the destination, from the old header; the type
     * grew by one from 1.X to 2.0 and this is a VM file */
    type = GFT_VM;
    flags = Get16(hdr + GFHO_FLAGS);
    release.RN_major = Get16(hdr + GFHO_RELEASE);
    release.RN_minor = Get16(hdr + GFHO_RELEASE + 2);
    release.RN_change = Get16(hdr + GFHO_RELEASE + 4);
    release.RN_engineering = Get16(hdr + GFHO_RELEASE + 6);
    protocol.PN_major = Get16(hdr + GFHO_PROTOCOL);
    protocol.PN_minor = Get16(hdr + GFHO_PROTOCOL + 2);
    memcpy(token.GT_chars, hdr + GFHO_TOKEN, TOKEN_CHARS_LENGTH);
    token.GT_manufID = Get16(hdr + GFHO_TOKEN + TOKEN_CHARS_LENGTH);
    memcpy(creator.GT_chars, hdr + GFHO_CREATOR, TOKEN_CHARS_LENGTH);
    creator.GT_manufID = Get16(hdr + GFHO_CREATOR + TOKEN_CHARS_LENGTH);
    memcpy(notes, hdr + GFHO_USER_NOTES, sizeof(notes));
    memset(attrs, 0, sizeof(attrs));
    attrs[0].FEAD_attr = FEA_FILE_TYPE;
    attrs[0].FEAD_value = &type;
    attrs[0].FEAD_size = sizeof(type);
    attrs[1].FEAD_attr = FEA_FLAGS;
    attrs[1].FEAD_value = &flags;
    attrs[1].FEAD_size = sizeof(flags);
    attrs[2].FEAD_attr = FEA_RELEASE;
    attrs[2].FEAD_value = &release;
    attrs[2].FEAD_size = sizeof(release);
    attrs[3].FEAD_attr = FEA_PROTOCOL;
    attrs[3].FEAD_value = &protocol;
    attrs[3].FEAD_size = sizeof(protocol);
    attrs[4].FEAD_attr = FEA_TOKEN;
    attrs[4].FEAD_value = &token;
    attrs[4].FEAD_size = sizeof(token);
    attrs[5].FEAD_attr = FEA_CREATOR;
    attrs[5].FEAD_value = &creator;
    attrs[5].FEAD_size = sizeof(creator);
    attrs[6].FEAD_attr = FEA_USER_NOTES;
    attrs[6].FEAD_value = notes;
    attrs[6].FEAD_size = sizeof(notes);
    /* (as in the asm, an error here is not one of the conversion) */
    FileSetHandleExtAttributes(f->destFile, FEA_MULTIPLE, attrs,
			       sizeof(attrs) / sizeof(attrs[0]));

    /* the 2.0 VMFileHeader: the header's size stays, its position moves
     * down; the unchanged position says how much comes before it */
    memset(vfh, 0, sizeof(vfh));
    Set16(vfh + VMFH_SIGNATURE, VM_FILE_SIG);
    f->headerSize = Get16(hdr + VMFHO_HEADER_SIZE);
    Set16(vfh + VMFH_HEADER_SIZE, f->headerSize);
    f->headerPos = Get32(hdr + VMFHO_HEADER_POS);
    Set32(vfh + VMFH_HEADER_POS, f->headerPos - CVM_POS_ADJUST);
    if (FileWrite(f->destFile, vfh, VMFH_SIZE, FALSE) != VMFH_SIZE) {
	e = ThreadGetError();
	if (!e)
	    e = ERROR_SHORT_READ_WRITE;
	goto error;
    }
    return 0;

error:
    ConvertVMCloseFilesOnError(f);
    return e;
}

/***********************************************************************
 *		ConvertVMBulkTransfer
 ***********************************************************************
 * count bytes copied from the source to the destination as they are.
 * 0, or the error (everything closed and the destination deleted).
 */
static word ConvertVMBulkTransfer(ConvertVMFrame *f, dword count)
{
    word size, n, e;
    MemHandle mh;
    byte *buf;

    if (!count)
	return 0;
    size = count < CVM_FILE_BUF_SIZE ? (word) count : CVM_FILE_BUF_SIZE;
    mh = MemAlloc(size, HF_DYNAMIC, HAF_STANDARD_LOCK);
    if (!mh) {
	ConvertVMCloseFilesOnError(f);
	return ERROR_INSUFFICIENT_MEMORY;
    }
    buf = MemDeref(mh);
    while (count) {
	n = count < size ? (word) count : size;
	if (FileRead(f->sourceFile, buf, n, FALSE) != n ||
	    FileWrite(f->destFile, buf, n, FALSE) != n) {
	    e = ThreadGetError();
	    if (!e)
		e = ERROR_SHORT_READ_WRITE;
	    MemFree(mh);
	    ConvertVMCloseFilesOnError(f);
	    return e;
	}
	count -= n;
    }
    MemFree(mh);
    return 0;
}

/***********************************************************************
 *		ConvertVMCopyVMHeader
 ***********************************************************************
 * The VM header converted and written: file positions moved, DB ids
 * changed, VMAO_PRESERVE_HANDLES turned into VMBF_PRESERVE_HANDLE.
 * 0, or the error (everything closed and the destination deleted).
 */
static word ConvertVMCopyVMHeader(ConvertVMFrame *f)
{
    byte *h, *b, attrs;
    word last, uid, e;
    MemHandle mh;

    mh = MemAlloc(f->headerSize, HF_DYNAMIC, HAF_STANDARD_LOCK);
    if (!mh) {
	ConvertVMCloseFilesOnError(f);
	return ERROR_INSUFFICIENT_MEMORY;
    }
    h = MemDeref(mh);
    if (FileRead(f->sourceFile, h, f->headerSize, FALSE) != f->headerSize) {
	e = ThreadGetError();
	if (!e)
	    e = ERROR_SHORT_READ_WRITE;
	goto error;
    }
    attrs = h[VMH_ATTRIBUTES];
    last = Get16(h + VMH_LAST_HANDLE);
    e = ERROR_FILE_FORMAT_MISMATCH;	/* (not checked by the asm) */
    if (last > f->headerSize || last < VMH_BLOCK_TABLE + VMBH_SIZE ||
	(last - VMH_BLOCK_TABLE) % VMBH_SIZE)
	goto error;

    for (b = h + VMH_BLOCK_TABLE; b < h + last; b += VMBH_SIZE) {
	if (b[VMBH_SIG] & VM_IN_USE_BIT) {
	    /* VMAO_PRESERVE_HANDLES meant this for every block */
	    if (attrs & VMAO_PRESERVE_HANDLES)
		b[VMBH_FLAGS] |= VMBF_PRESERVE_HANDLE;
	    uid = Get16(b + VMBH_UID);
	    if (uid == DB_OLD_ITEM_BLOCK_ID)
		uid = DB_ITEM_BLOCK_ID;
	    else if (uid == DB_OLD_GROUP_ID)
		uid = DB_GROUP_ID;
	    else if (uid == DB_OLD_MAP_ID) {
		/* the map block is recorded in VMH_dbMapBlock (formerly
		 * VMHO_mapExtra) too */
		Set16(h + VMH_DB_MAP_BLOCK, (word) (b - h));
		uid = DB_MAP_ID;
	    }
	    Set16(b + VMBH_UID, uid);
	}
	/* a block (free or used) with space in the file: not
	 * VMBH_fileSize, the high word of a free block's size */
	if (Get32(b + VMBH_FILE_POS))
	    Set32(b + VMBH_FILE_POS, Get32(b + VMBH_FILE_POS) - CVM_POS_ADJUST);
    }

    /* 1.X documents with objects were always used by one thread; the
     * objects are not relocated until the file is converted */
    if (attrs & VMA_OBJECT_RELOC)
	attrs |= VMA_SINGLE_THREAD_ACCESS;
    attrs &= ~(VMAO_PRESERVE_HANDLES | VMA_OBJECT_RELOC);
    h[VMH_ATTRIBUTES] = attrs;

    if (FileWrite(f->destFile, h, f->headerSize, FALSE) != f->headerSize) {
	e = ThreadGetError();
	if (!e)
	    e = ERROR_SHORT_READ_WRITE;
	goto error;
    }
    MemFree(mh);
    return 0;

error:
    MemFree(mh);
    ConvertVMCloseFilesOnError(f);
    return e;
}

/***********************************************************************
 *		ConvertVMFile
 ***********************************************************************
 * A 1.X VM file converted to 2.0 in place: path relative to the current
 * directory (disk 0) or to the root of disk.  0, or the FileError.  A
 * read-only file is made writable first.
 */
word _pascal _export ConvertVMFile(const char *path, DiskHandle disk)
{
    ConvertVMFrame f;
    FileAttrs fa;
    FileHandle fh;
    word e;
    const char *newName;

    memset(&f, 0, sizeof(f));
    f.fileName = path;
    if (disk) {
	FilePushDir();
	if (!FileSetCurrentPath(disk, "\\")) {
	    e = ThreadGetError();
	    goto done;
	}
    }

    fa = FileGetAttributes(path);
    e = ThreadGetError();
    if (e)
	goto done;
    if (fa & FA_RDONLY) {
	e = FileSetAttributes(path, (FileAttrs) (fa & ~FA_RDONLY));
	if (e)
	    goto done;
    }
    fh = FileOpen(path, FILE_DENY_W | FILE_ACCESS_R);
    if (!fh) {
	e = ThreadGetError();
	goto done;
    }
    f.sourceFile = fh;

    e = ConvertVMCreateDest(&f);
    if (e)
	goto done;
    e = ConvertVMCopyFileHeader(&f);
    if (e)
	goto done;
    /* everything up to the VM header, the header, the rest */
    e = ConvertVMBulkTransfer(&f, f.headerPos - VMFHO_SIZE);
    if (e)
	goto done;
    e = ConvertVMCopyVMHeader(&f);
    if (e)
	goto done;
    e = ConvertVMBulkTransfer(&f, FileSize(f.sourceFile) - f.headerPos -
				  f.headerSize);
    if (e)
	goto done;

    FileClose(f.destFile, FALSE);
    FileClose(f.sourceFile, FALSE);

    /* the source goes; the destination takes its name */
    e = FileDelete(path);
    if (e) {
	FileDelete(f.destName);
	MemFree(f.destNameH);
	goto done;
    }
    newName = f.finalComp == path ? path : f.finalComp + 1;
    FileRename(f.destName, newName);
    MemFree(f.destNameH);
    e = 0;

done:
    if (disk)
	FilePopDir();
    return e;
}
