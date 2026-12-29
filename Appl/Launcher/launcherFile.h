/***********************************************************************
 * launcherFile.h -- the launcher file of Port32: what GeoManager's
 * Create/Edit DOS Launcher box writes and the launcher application
 * (Appl/Launcher) runs.  Port32/ABI.md 13if.
 *
 * In the 16-bit GEOS a DOS launcher is a copy of the master launcher
 * geode whose LauncherStrings resource (and monikers) GeoManager
 * rewrote (cmainCreateLauncher.asm).  A Port32 geode (ELF, DXE3) cannot
 * be rewritten like that, so a Port32 launcher is a small GEOS data
 * file: the GEOS header carries the icon token (FEA_TOKEN) and the token
 * of the launcher application as creator (FEA_CREATOR), so that opening
 * it starts the launcher with the file as its document.  The body holds
 * the chunks of the LauncherStrings resource, in the order of the
 * chunks (LauncherDataChunks of cdesktopConstant.def):
 *
 *	"GLNF"			the signature
 *	word 1			the version
 *	byte			the flags (LDF_*)
 *	string x7		LDC_LAUNCH_FILE (the path of the program
 *				on its disk), LDC_ARGUMENTS,
 *				LDC_WORKING_DIRECTORY, LDC_CHECKFILE1,
 *				LDC_CHECKFILE2, LDC_DOCFILE,
 *				LDC_APPORDOCCUSTOMTEXT; null terminated
 *	GeodeToken		LDC_DOCREADERTOKEN (4 characters, the
 *				manufacturer's ID as a word)
 *	word, bytes		LDC_DISK_HANDLE: the size and the DiskSave
 *				buffer of the program's disk
 *
 * The reader also takes a launcher of the 16-bit GEOS (a geode file):
 * its LauncherStrings resource (resource 3) is found as
 * GeodeFindResource does and its chunks are read.  Such a launcher
 * stays editable and runs, as long as its disk (the DiskSave buffer)
 * can be restored.
 ***********************************************************************/
#ifndef _LAUNCHERFILE_H_
#define _LAUNCHERFILE_H_

#include <geos.h>
#include <file.h>
#include <geode.h>
#include <string.h>
#include <stdlib.h>

#define LAUNCHERFILE_SIGNATURE	"GLNF"
#define LAUNCHERFILE_VERSION	1

#ifndef LDF_PROMPT_USER
/* LauncherDataFlags (launcherClass.goh has them for the launcher) */
#define LDF_PROMPT_USER		0x80
#define LDF_NO_ARGS		0x40
#define LDF_PROMPT_ARGS		0x20
#define LDF_ARGS_SET		0x10
#define LDF_PROMPT_FILE		0x08
#define LDF_CONFIRM		0x04
#define LDF_PROMPT_DOC		0x02
#endif

#define LF_FULL		(PATH_BUFFER_SIZE + FILE_LONGNAME_BUFFER_SIZE)
#define LF_CUSTOM	512
#define LF_DISKSAVE	512

typedef struct {
    byte	LFD_flags;
    char	LFD_launchFile[LF_FULL];
    char	LFD_arguments[LF_FULL];
    char	LFD_workingDirectory[LF_FULL];
    char	LFD_checkFile1[PATH_BUFFER_SIZE];
    char	LFD_checkFile2[PATH_BUFFER_SIZE];
    char	LFD_docFile[PATH_BUFFER_SIZE];
    char	LFD_customText[LF_CUSTOM];
    GeodeToken	LFD_docReaderToken;
    word	LFD_diskSaveSize;
    byte	LFD_diskSave[LF_DISKSAVE];
} LauncherFileData;

/* the strings of the launcher file in the order of the chunks, with the
 * sizes of their buffers */
#define LF_STRINGS(X) \
    X(LFD_launchFile) X(LFD_arguments) X(LFD_workingDirectory) \
    X(LFD_checkFile1) X(LFD_checkFile2) X(LFD_docFile) X(LFD_customText)

/* the file's chunk (index of the launcher's chunk table, LDC / 2) of
 * every string of a 16-bit launcher: 1 file, 2 arguments, 3 directory,
 * 4 and 5 check files, 7 doc file, 9 custom text; 0 the flags, 6 the
 * saved disk, 8 the document reader's token */

/* a 16-bit geode file: the executable file header (24 bytes) and the
 * part of the core block that is in the file (64 bytes) come first,
 * then the imported library table (14 bytes each), the exported entry
 * table (4 bytes each) and the resource tables (GeodeFindResource) */
#define LF16_EFH_SIZE		24
#define LF16_CORE_SIZE		64
#define LF16_ILE_SIZE		14
#define LF16_LAUNCHERSTRINGS	3
#define LF16_MAX_RESOURCE	8192

static int LFSetPos(FileHandle fh, dword pos)
{
    return FilePos(fh, pos, FILE_POS_START) == pos;
}

static word LFWord(const byte *b)
{
    return (word) (b[0] | (b[1] << 8));
}

/* the chunk i of the LMem block `blk' (size `size'): its data and its
 * size, or NULL */
static const byte *LFChunk16(const byte *blk, word size, word index,
			     word *chunkSize)
{
    word table, off, sz;

    if (size < 16) {
	return NULL;
    }
    table = LFWord(blk + 2);
    if ((dword) table + 2 * index + 2 > size) {
	return NULL;
    }
    off = LFWord(blk + table + 2 * index);
    if (off < 2 || off >= size) {
	return NULL;
    }
    sz = LFWord(blk + off - 2);
    if (sz < 2 || off - 2 + sz > size) {
	return NULL;
    }
    *chunkSize = sz - 2;
    return blk + off;
}

static void LFCopyString(char *dst, word dstSize, const byte *src,
			 word srcSize)
{
    word n = 0;

    while (n < srcSize && src[n] && n < dstSize - 1) {
	dst[n] = (char) src[n];
	n++;
    }
    dst[n] = 0;
}

/* LauncherFileRead16: the launcher of a 16-bit GEOS */
static word LauncherFileRead16(FileHandle fh, LauncherFileData *d)
{
    byte efh[LF16_EFH_SIZE];
    byte w[4];
    word resCount, impCount, expCount, resSize;
    dword base, resPos;
    byte *blk;
    const byte *c;
    word cs;
    word err = ERROR_ATTR_NOT_SUPPORTED;

    if (!LFSetPos(fh, 0) ||
	FileRead(fh, efh, LF16_EFH_SIZE, FALSE) != LF16_EFH_SIZE) {
	return err;
    }
    resCount = LFWord(efh + 8);
    impCount = LFWord(efh + 10);
    expCount = LFWord(efh + 12);
    if (resCount <= LF16_LAUNCHERSTRINGS || impCount > 64 || expCount > 256) {
	return err;
    }
    base = LF16_EFH_SIZE + LF16_CORE_SIZE + (dword) impCount * LF16_ILE_SIZE +
	   (dword) expCount * 4;
    if (!LFSetPos(fh, base + 2 * LF16_LAUNCHERSTRINGS) ||
	FileRead(fh, w, 2, FALSE) != 2) {
	return err;
    }
    resSize = LFWord(w);
    if (resSize < 16 || resSize > LF16_MAX_RESOURCE) {
	return err;
    }
    if (!LFSetPos(fh, base + 2 * (dword) resCount +
		      4 * LF16_LAUNCHERSTRINGS) ||
	FileRead(fh, w, 4, FALSE) != 4) {
	return err;
    }
    resPos = (dword) LFWord(w) | ((dword) LFWord(w + 2) << 16);
    blk = (byte *) malloc(resSize);
    if (blk == NULL) {
	return ERROR_INSUFFICIENT_MEMORY;
    }
    if (!LFSetPos(fh, resPos) ||
	FileRead(fh, blk, resSize, FALSE) != resSize) {
	free(blk);
	return err;
    }
    memset(d, 0, sizeof(*d));
    c = LFChunk16(blk, resSize, 0, &cs);
    if (c == NULL || cs < 1) {
	free(blk);
	return err;
    }
    d->LFD_flags = c[0];
#define LF16_STR(i, field) \
    if ((c = LFChunk16(blk, resSize, i * 2, &cs)) != NULL) { \
	LFCopyString(d->field, sizeof(d->field), c, cs); \
    }
    LF16_STR(1, LFD_launchFile)
    LF16_STR(2, LFD_arguments)
    LF16_STR(3, LFD_workingDirectory)
    LF16_STR(4, LFD_checkFile1)
    LF16_STR(5, LFD_checkFile2)
    LF16_STR(7, LFD_docFile)
    LF16_STR(9, LFD_customText)
#undef LF16_STR
    if ((c = LFChunk16(blk, resSize, 6 * 2, &cs)) != NULL &&
	cs <= LF_DISKSAVE) {
	memcpy(d->LFD_diskSave, c, cs);
	d->LFD_diskSaveSize = cs;
    }
    if ((c = LFChunk16(blk, resSize, 8 * 2, &cs)) != NULL &&
	cs >= sizeof(GeodeToken)) {
	memcpy(&d->LFD_docReaderToken, c, sizeof(GeodeToken));
    }
    free(blk);
    return 0;
}

/* LauncherFileRead: the launcher file `fh' (positioned anywhere) into
 * *d; the error or 0 */
static word LauncherFileRead(FileHandle fh, LauncherFileData *d)
{
    byte head[7];
    byte *buf;
    dword size;
    word n;
    const byte *p, *end;

    if (!LFSetPos(fh, 0)) {
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    n = FileRead(fh, head, sizeof(head), FALSE);
    if (n != sizeof(head) || memcmp(head, LAUNCHERFILE_SIGNATURE, 4) != 0) {
	return LauncherFileRead16(fh, d);
    }
    if (LFWord(head + 4) != LAUNCHERFILE_VERSION) {
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    size = FileSize(fh);
    if (size < sizeof(head) || size > 16384) {
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    buf = (byte *) malloc(size);
    if (buf == NULL) {
	return ERROR_INSUFFICIENT_MEMORY;
    }
    if (!LFSetPos(fh, 0) || FileRead(fh, buf, size, FALSE) != size) {
	free(buf);
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    memset(d, 0, sizeof(*d));
    d->LFD_flags = buf[6];
    p = buf + 7;
    end = buf + size;
#define LF_READ_STR(field) \
    { \
	const byte *q = p; \
	while (q < end && *q) { \
	    q++; \
	} \
	if (q >= end) { \
	    free(buf); \
	    return ERROR_ATTR_NOT_SUPPORTED; \
	} \
	LFCopyString(d->field, sizeof(d->field), p, q - p); \
	p = q + 1; \
    }
    LF_STRINGS(LF_READ_STR)
#undef LF_READ_STR
    if (end - p < (long) (sizeof(GeodeToken) + 2)) {
	free(buf);
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    memcpy(&d->LFD_docReaderToken, p, sizeof(GeodeToken));
    p += sizeof(GeodeToken);
    n = LFWord(p);
    p += 2;
    if (n > LF_DISKSAVE || end - p < n) {
	free(buf);
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    memcpy(d->LFD_diskSave, p, n);
    d->LFD_diskSaveSize = n;
    free(buf);
    return 0;
}

/* LauncherFileWrite: *d as a launcher file into `fh' (the file's
 * extended attributes, the tokens and the file type, are the caller's);
 * the error or 0 */
static word LauncherFileWrite(FileHandle fh, const LauncherFileData *d)
{
    byte head[7];
    byte two[2];

    memcpy(head, LAUNCHERFILE_SIGNATURE, 4);
    head[4] = LAUNCHERFILE_VERSION & 0xff;
    head[5] = LAUNCHERFILE_VERSION >> 8;
    head[6] = d->LFD_flags;
    if (!LFSetPos(fh, 0)) {
	return ERROR_ATTR_NOT_SUPPORTED;
    }
    if (FileWrite(fh, head, sizeof(head), FALSE) != sizeof(head)) {
	return ERROR_SHORT_READ_WRITE;
    }
#define LF_WRITE_STR(field) \
    { \
	word len = (word) strlen(d->field) + 1; \
	if (FileWrite(fh, d->field, len, FALSE) != len) { \
	    return ERROR_SHORT_READ_WRITE; \
	} \
    }
    LF_STRINGS(LF_WRITE_STR)
#undef LF_WRITE_STR
    if (FileWrite(fh, &d->LFD_docReaderToken, sizeof(GeodeToken), FALSE) !=
	sizeof(GeodeToken)) {
	return ERROR_SHORT_READ_WRITE;
    }
    two[0] = d->LFD_diskSaveSize & 0xff;
    two[1] = d->LFD_diskSaveSize >> 8;
    if (FileWrite(fh, two, 2, FALSE) != 2) {
	return ERROR_SHORT_READ_WRITE;
    }
    if (d->LFD_diskSaveSize &&
	FileWrite(fh, d->LFD_diskSave, d->LFD_diskSaveSize, FALSE) !=
	d->LFD_diskSaveSize) {
	return ERROR_SHORT_READ_WRITE;
    }
    FileTruncate(fh, FilePos(fh, 0, FILE_POS_RELATIVE), FALSE);
    return 0;
}

#endif /* _LAUNCHERFILE_H_ */
