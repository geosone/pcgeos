/*
 * fileddWrite.c -- after fileddWrite.asm: the writing of a body received.
 * The first block is the extended attributes (the file is made then: a
 * file that is not a GEOS file is a native file), the others are data.
 * The file gets its attributes when it is complete.
 */
#include "fileddInt.h"

/* FileDDWriteInitialize (DR_MBDD_WRITE_INITIALIZE): DR_si = the token */
Boolean FileDDWriteInitialize(DriverRegs *r)
{
    MemHandle token = FDDStateAlloc(sizeof(FileDDWriteState));

    if (!token) {
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    r->DR_si = token;
    return FALSE;
}

/* the file type the attributes say: TRUE if it is not a GEOS file or says
 * nothing */
static Boolean CheckIfNative(const byte *b, word count)
{
    const FileDDWireAttr *w = (const FileDDWireAttr *) b;
    word i;

    for (i = 0; i < count; i++)
	if (w[i].WEA_attr == FEA_FILE_TYPE) {
	    word type;

	    memcpy(&type, b + w[i].WEA_valueOffset, sizeof(type));
	    return type == GFT_NOT_GEOS_FILE;
	}
    return TRUE;
}

/*
 * CreateFile: the first block: the file is made (in the library's
 * directory), the attributes are kept (a copy) until it is complete
 */
static Boolean CreateFile(FileDDWriteState *s, MemHandle attrs, word size,
			  word count, DriverRegs *r)
{
    const byte *b = MemLock(attrs);
    FileCreateFlags flags = (FileCreateFlags)
	(FILE_ACCESS_W | FILE_DENY_W | (CheckIfNative(b, count) ?
					FCF_NATIVE : 0));
    MemHandle copy = MemAlloc(size ? size : 1, HF_DYNAMIC | HF_SHARABLE,
			      HAF_LOCK);

    if (!copy) {
	MemUnlock(attrs);
	r->DR_ax = ME_NOT_ENOUGH_MEMORY;
	return TRUE;
    }
    memcpy(MemDeref(copy), b, size);
    MemUnlock(attrs);
    MemUnlock(copy);
    s->FWS_fileHandle = FDDCreateInMailboxDir(s->FWS_filename, flags,
					      FILE_ATTR_NORMAL,
					      &s->FWS_diskHandle);
    if (!s->FWS_fileHandle) {
	MemFree(copy);
	r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	return TRUE;
    }
    s->FWS_extAttrs = copy;
    s->FWS_extAttrsCount = count;
    s->FWS_error = 0;
    r->DR_ax = 1;			/* the caller frees its block */
    return FALSE;
}

/*
 * FileDDWriteNextBlock (DR_MBDD_WRITE_NEXT_BLOCK; DR_si = the token, DR_bx
 * the block, DR_cx its bytes, DR_dx the word of the sending driver: for
 * the attributes their number): DR_ax = 1, the caller frees the block.
 */
Boolean FileDDWriteNextBlock(DriverRegs *r)
{
    FileDDWriteState *s = FDDStateLock(r->DR_si);
    MemHandle block = (MemHandle) r->DR_bx;
    word size = (word) r->DR_cx;

    if (!s->FWS_fileHandle)
	return CreateFile(s, block, size, (word) r->DR_dx, r);
    if (s->FWS_error) {
	r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	return TRUE;
    }
    FileWrite(s->FWS_fileHandle, MemLock(block), size, FALSE);
    MemUnlock(block);
    if (ThreadGetError()) {
	s->FWS_error = ThreadGetError();
	r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	return TRUE;
    }
    r->DR_ax = 1;
    return FALSE;
}

static void FreeState(MemHandle token, FileDDWriteState *s)
{
    if (s->FWS_extAttrs)
	MemFree(s->FWS_extAttrs);
    FDDStateFree(token);
}

/*
 * FileDDWriteComplete (DR_MBDD_WRITE_COMPLETE; DR_si = the token, DR_farPtr =
 * the buffer of the app-ref): the file is closed and has its attributes; a
 * failure deletes it.
 */
Boolean FileDDWriteComplete(DriverRegs *r)
{
    MemHandle token = r->DR_si;
    FileDDWriteState *s = FDDStateLock(token);
    FileDDAppRef *app = r->DR_farPtr;
    word e = 0;

    if (!s->FWS_fileHandle || !s->FWS_extAttrs) {
	/* no block came at all */
	if (s->FWS_fileHandle)
	    FileClose(s->FWS_fileHandle, FALSE);
	FreeState(token, s);
	r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	return TRUE;
    }
    if (FileClose(s->FWS_fileHandle, FALSE))
	e = ERROR_SHORT_READ_WRITE;
    if (!e && s->FWS_error)
	e = s->FWS_error;
    if (!e)
	e = FDDFileSetExtAttributes(s->FWS_diskHandle, s->FWS_filename,
				    s->FWS_extAttrs, s->FWS_extAttrsCount);
    if (e) {
	FDDFileDelete(s->FWS_diskHandle, s->FWS_filename);
	FreeState(token, s);
	r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	return TRUE;
    }
    app->FAR_diskHandle = s->FWS_diskHandle;
    strcpy((char *) app + sizeof(DiskHandle), s->FWS_filename);
    FreeState(token, s);
    return FALSE;
}

/* FileDDWriteCancel (DR_MBDD_WRITE_CANCEL; DR_si = the token): what came goes */
Boolean FileDDWriteCancel(DriverRegs *r)
{
    MemHandle token = r->DR_si;
    FileDDWriteState *s = FDDStateLock(token);

    if (s->FWS_fileHandle) {
	FileClose(s->FWS_fileHandle, FALSE);
	FDDFileDelete(s->FWS_diskHandle, s->FWS_filename);
    }
    FreeState(token, s);
    return FALSE;
}
