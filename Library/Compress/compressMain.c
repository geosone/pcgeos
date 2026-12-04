/*
 * compressMain.c -- after compressMain.asm: CompressDecompress, the
 * routine of the compression library (compress.lib, "PKware Compression
 * Library"): data compressed or decompressed with the PKWARE Data
 * Compression Library (implode.c, explode.c), from a buffer or a file
 * to a buffer or a file.
 *
 * Port32 (Port32/ABI.md section 13bd): the state of a call is its own
 * (compressVariable.h), so the library has no entry routine (the asm's
 * CompressLibraryEntry allocated and freed the semaphore that let one
 * call run at a time); the work buffer has the size of the 32-bit
 * structures.
 */
#include "compressConstant.h"
#include "compressVariable.h"
#include <heap.h>
#include <ec.h>

/*
 * CompressDecompress: the source (sourceBuffer of sourceBufferSize
 * bytes, or the file sourceFileHandle from its position) compressed
 * (decompressed with CLF_DECOMPRESS) to destBuffer or the file
 * destFileHandle; CLF_MOSTLY_ASCII compresses for text; the number of
 * bytes written out, 0 if there was an error
 */
word _pascal CompressDecompress(CompLibFlags flags,
				FileHandle sourceFileHandle,
				void *sourceBuffer,
				word sourceBufferSize,
				FileHandle destFileHandle,
				void *destBuffer)
{
    CompressState s;
    MemHandle mh;
    unsigned int err;

    s.CS_flags = flags;
    s.CS_sourceBuffer = sourceBuffer;
    s.CS_destBuffer = destBuffer;
    s.CS_sourceFile = sourceFileHandle;
    s.CS_destFile = destFileHandle;
    s.CS_bytesTotal = sourceBufferSize;
    s.CS_bytesWritten = 0;
    s.CS_compressType = (flags & CLF_MOSTLY_ASCII) ? PK_CMP_ASCII
						   : PK_CMP_BINARY;
    s.CS_dictionarySize = PK_DICT_SIZE;

    /* the work buffer */
    mh = MemAlloc((flags & CLF_DECOMPRESS) ? PK_DECOMPRESS_BUFFER
					   : PK_COMPRESS_BUFFER,
		  HF_DYNAMIC, HAF_LOCK | HAF_ZERO_INIT);
    if (!mh)
	return 0;
    if (flags & CLF_DECOMPRESS)
	err = explode(ReadData, WriteData, MemDeref(mh), &s);
    else
	err = implode(ReadData, WriteData, MemDeref(mh), &s,
		      &s.CS_compressType, &s.CS_dictionarySize);
    EC_ERROR_IF(err != PKZE_NO_ERROR && err != PKZE_ABORT, COMPRESS_ERROR);
    MemFree(mh);
    if (err != PKZE_NO_ERROR)
	return 0;
    EC_ERROR_IF(!s.CS_bytesWritten, -1);
    return s.CS_bytesWritten;
}
