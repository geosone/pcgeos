/*
 * sharedCache.c -- after sharedCache.asm: the output and the input cache
 * of a file (GetDiskClusterSize, AllocateCacheBlock,
 * OutputCacheAttach/Write/Flush/Destroy, InputCacheAttach/GetChar/
 * UnGetChar/Destroy), the same as the database libraries have
 * (DBCommon/dbCommonUtil.goc).  The cache is a malloc'd structure, the
 * calls take the pointer where the asm took the block handle in bx, and
 * what the asm returned in the carry is the return value (TRUE: error or
 * end of file).
 */
#include <geos.h>
#include <disk.h>
#include <string.h>
#include <stdlib.h>
#include <thread.h>
#include "lotus123Constant.h"

/***********************************************************************
 *		GetDiskClusterSize
 ***********************************************************************
 * SYNOPSIS:	The size of a block of the disk of the file, at most
 *		MAX_CACHE_SIZE
 ***********************************************************************/
static word
GetDiskClusterSize(FileHandle file)
{
    DiskInfoStruct volumeInfo;
    word size;

    memset(&volumeInfo, 0, sizeof(volumeInfo));
    if (DiskGetVolumeInfo(FileGetDiskHandle(file), &volumeInfo))
	return MAX_CACHE_SIZE;	/* (the asm: a fatal error in EC) */
    size = volumeInfo.DIS_blockSize;
    if (size == 0 || size > MAX_CACHE_SIZE)
	size = MAX_CACHE_SIZE;
    return size;
}

/***********************************************************************
 *		AllocateCacheBlock
 ***********************************************************************
 * RETURN:	the cache, NULL if there is no memory
 ***********************************************************************/
static LotusCache *
AllocateCacheBlock(FileHandle file)
{
    LotusCache *c;
    word size = GetDiskClusterSize(file);

    c = malloc(sizeof(LotusCache));
    if (!c)
	return NULL;
    c->buf = malloc(size);
    if (!c->buf) {
	free(c);
	return NULL;
    }
    c->file = file;
    c->size = c->block = size;
    c->offset = 0;
    c->eof = FALSE;
    return c;
}

/***********************************************************************
 *		OutputCacheAttach
 ***********************************************************************
 * SYNOPSIS:	Create the output cache of a file
 ***********************************************************************/
LotusCache *
OutputCacheAttach(FileHandle file)
{
    return AllocateCacheBlock(file);
}

/***********************************************************************
 *		OutputCacheWrite
 ***********************************************************************
 * SYNOPSIS:	Write bytes into the cache, the cache is flushed when it
 *		is full
 * RETURN:	TRUE if the flush failed (the file is closed for the
 *		cache then: the asm's EC check)
 ***********************************************************************/
Boolean
OutputCacheWrite(LotusCache *c, const void *data, word bytes)
{
    const byte *src = data;

    while (bytes) {
	word room = c->size - c->offset;

	if (room > bytes) {		/* it all fits */
	    memcpy(c->buf + c->offset, src, bytes);
	    c->offset += bytes;
	    return FALSE;
	}
	/* fill the cache up, flush it, go on with the rest */
	memcpy(c->buf + c->offset, src, room);
	c->offset += room;
	src += room;
	bytes -= room;
	if (OutputCacheFlush(c))
	    return TRUE;
    }
    return FALSE;
}

/***********************************************************************
 *		OutputCacheFlush
 ***********************************************************************
 * SYNOPSIS:	Write the cache to the file
 * RETURN:	TRUE if the write failed
 ***********************************************************************/
Boolean
OutputCacheFlush(LotusCache *c)
{
    word count = c->offset;

    if (!count)
	return FALSE;
    if (FileWrite(c->file, c->buf, count, FALSE) != count ||
	ThreadGetError()) {
	c->file = 0;			/* no more calls after an error */
	return TRUE;
    }
    c->offset = 0;
    return FALSE;
}

/***********************************************************************
 *		OutputCacheDestroy
 ***********************************************************************/
void
OutputCacheDestroy(LotusCache *c)
{
    if (!c)
	return;
    free(c->buf);
    free(c);
}

/***********************************************************************
 *		InputCacheAttach
 ***********************************************************************
 * SYNOPSIS:	Create the input cache of a file: empty, the first
 *		character read fills it
 ***********************************************************************/
LotusCache *
InputCacheAttach(FileHandle file)
{
    LotusCache *c = AllocateCacheBlock(file);

    if (c) {
	c->eof = FALSE;
	c->offset = c->size;		/* all read: the next one reads */
    }
    return c;
}

/***********************************************************************
 *		InputCacheGetChar
 ***********************************************************************
 * SYNOPSIS:	The next character of the file
 * RETURN:	TRUE at the end of the file (*ch is EOF_CHAR) and after a
 *		read error (*ch is the error code, ThreadGetError has it)
 ***********************************************************************/
Boolean
InputCacheGetChar(LotusCache *c, word *ch)
{
    for (;;) {
	word cnt, err;

	if (c->offset != c->size) {
	    *ch = c->buf[c->offset++];
	    return FALSE;
	}
	*ch = EOF_CHAR;
	if (c->eof)
	    return TRUE;
	/* read the next block (the cache holds the block size in `size'
	 * until a short read) */
	cnt = FileRead(c->file, c->buf, c->block, FALSE);
	err = ThreadGetError();
	c->offset = 0;
	if (!err) {
	    c->size = c->block;		/* a whole block */
	    continue;
	}
	c->size = cnt;
	c->eof = TRUE;
	if (err == ERROR_SHORT_READ_WRITE)
	    continue;			/* what came before the end */
	*ch = err;			/* the error, as the asm (ax) */
	return TRUE;			/* some kind of disk error */
    }
}

/***********************************************************************
 *		InputCacheUnGetChar
 ***********************************************************************
 * SYNOPSIS:	Give the last character back (not across a block)
 ***********************************************************************/
void
InputCacheUnGetChar(LotusCache *c)
{
    c->offset--;
}

/***********************************************************************
 *		InputCacheDestroy
 ***********************************************************************/
void
InputCacheDestroy(LotusCache *c)
{
    OutputCacheDestroy(c);
}
