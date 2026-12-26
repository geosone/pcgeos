/*
 * fileddRead.c -- after fileddRead.asm: the reading of a body for a
 * transmission.  The first block is the extended attributes of the file
 * (the wire format of fileddInt.h), then the data, blocks of
 * FILE_DATA_DRIVER_BLOCK_SIZE bytes.
 */
#include "fileddInt.h"

/*
 * FileDDReadInitialize (DR_MBDD_READ_INITIALIZE; DR_farPtr = the mbox-ref):
 * DR_si = the token, DR_bx = the number of blocks (the attributes and the
 * data), DR_cx = the number of bytes of the data.
 */
Boolean FileDDReadInitialize(DriverRegs *r)
{
    const FileDDMboxRef *ref = r->DR_farPtr;
    FileHandle fh = FDDFileOpenWithDiskData(ref, (FileAccessFlags)
					    (FILE_DENY_W | FILE_ACCESS_R));
    dword size;
    MemHandle token;
    FileDDReadState *s;

    if (!fh) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    size = FileSize(fh);
    token = FDDStateAlloc(sizeof(FileDDReadState));
    if (!token) {
	FileClose(fh, FALSE);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    s = FDDStateLock(token);
    s->FRS_fileHandle = fh;
    s->FRS_sentExtAttrs = FALSE;
    r->DR_si = token;
    r->DR_bx = (size + FILE_DATA_DRIVER_BLOCK_SIZE - 1) /
	       FILE_DATA_DRIVER_BLOCK_SIZE + 1;
    r->DR_cx = size;
    return FALSE;
}

/*
 * ReadExtendedAttributes: the attributes of the file as a block of the wire
 * format: the descriptors, then the values and the names
 */
static Boolean ReadExtendedAttributes(FileHandle fh, DriverRegs *r)
{
    word count, i;
    MemHandle all = FileGetHandleAllExtAttributes(fh, &count);
    const FileExtAttrDesc *d;
    word size;
    MemHandle block;
    byte *b;
    FileDDWireAttr *w;
    word at;

    if (!all) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    d = MemDeref(all);
    size = count * sizeof(FileDDWireAttr);
    for (i = 0; i < count; i++) {
	size += d[i].FEAD_size;
	if (d[i].FEAD_name)
	    size += (word) strlen(d[i].FEAD_name) + 1;
    }
    block = MemAlloc(size, HF_DYNAMIC | HF_SHARABLE, HAF_LOCK | HAF_ZERO_INIT);
    if (!block) {
	MemFree(all);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    b = MemDeref(block);
    w = (FileDDWireAttr *) b;
    at = count * sizeof(FileDDWireAttr);
    for (i = 0; i < count; i++) {
	w[i].WEA_attr = d[i].FEAD_attr;
	w[i].WEA_size = d[i].FEAD_size;
	w[i].WEA_valueOffset = at;
	memcpy(b + at, d[i].FEAD_value, d[i].FEAD_size);
	at += d[i].FEAD_size;
	if (d[i].FEAD_name) {
	    word n = (word) strlen(d[i].FEAD_name) + 1;

	    w[i].WEA_nameOffset = at;
	    memcpy(b + at, d[i].FEAD_name, n);
	    at += n;
	}
    }
    MemFree(all);
    MemUnlock(block);
    r->DR_bx = block;
    r->DR_cx = size;
    r->DR_dx = count;
    return FALSE;
}

/*
 * ReadFileData: the next block of the data; DR_bx 0 at the end
 */
static Boolean ReadFileData(FileHandle fh, DriverRegs *r)
{
    MemHandle block = MemAlloc(FILE_DATA_DRIVER_BLOCK_SIZE,
			       HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
    word got;

    if (!block) {
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    got = FileRead(fh, MemDeref(block), FILE_DATA_DRIVER_BLOCK_SIZE, FALSE);
    if (ThreadGetError() && ThreadGetError() != ERROR_SHORT_READ_WRITE) {
	MemFree(block);
	r->DR_ax = ME_DATA_DRIVER_CANNOT_ACCESS_MESSAGE_BODY;
	return TRUE;
    }
    if (!got) {
	MemFree(block);
	r->DR_bx = 0;
	r->DR_cx = 0;
	r->DR_dx = 0;
	return FALSE;
    }
    MemUnlock(block);
    r->DR_bx = block;
    r->DR_cx = got;
    r->DR_dx = 0;
    return FALSE;
}

/*
 * FileDDReadNextBlock (DR_MBDD_READ_NEXT_BLOCK; DR_si = the token): DR_bx =
 * the block (the caller frees it), DR_cx its bytes, DR_dx the word for the
 * receiving driver (for the attributes: their number).
 */
Boolean FileDDReadNextBlock(DriverRegs *r)
{
    FileDDReadState *s = FDDStateLock(r->DR_si);

    if (!s->FRS_sentExtAttrs) {
	s->FRS_sentExtAttrs = TRUE;
	return ReadExtendedAttributes(s->FRS_fileHandle, r);
    }
    return ReadFileData(s->FRS_fileHandle, r);
}

/* FileDDReadComplete (DR_MBDD_READ_COMPLETE; DR_si = the token) */
Boolean FileDDReadComplete(DriverRegs *r)
{
    FileDDReadState *s = FDDStateLock(r->DR_si);

    FileClose(s->FRS_fileHandle, FALSE);
    FDDStateFree(r->DR_si);
    return FALSE;
}
