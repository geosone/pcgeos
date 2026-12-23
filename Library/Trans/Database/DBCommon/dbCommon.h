/*
 * dbCommon.h -- what the database translation libraries (CSV, DBase3,
 * DBase4) share (dbCommonConstant.def, dbCommonUtil.asm): the file
 * caches, the map of the fields and the default field names.
 *
 * Port32: the cache block is a malloc'd structure (the asm kept it in a
 * block of the heap), the calls take a pointer where the asm took the
 * block handle in bx, and what the asm returned in the carry is the
 * return value (TRUE: error / end of file).  No DBCS.
 */
#ifndef DBCOMMON_H
#define DBCOMMON_H

#include <geos.h>
#include <file.h>

#define DB_EOF		0xff		/* SBCS EOF (csvConstant.def) */
#define DB_MAX_CACHE_SIZE	3000

/* CacheInfoBlock, OutputCacheInfoBlock and InputCacheInfoBlock in one:
 * `size' is the number of bytes in buf that count (the output cache's is
 * the block size, the input cache's what was read last), `offset' the
 * next one to store or to read */
typedef struct {
    FileHandle	file;
    word	size;
    word	offset;
    word	block;			/* the size of a block read */
    Boolean	eof;			/* ICIB_EOF */
    byte	*buf;
} DBCache;

/* the map of the fields of a map list block (ChunkMapList) */
Boolean GetMappedRowAndColNumber(word *col, MemHandle mapBlock,
				 byte impexFlag);
#define DB_IF_IMPORT	0x02		/* ImpexFlag: IF_IMPORT */
#define DB_IF_EXPORT	0x01		/* IF_EXPORT */

DBCache *OutputCacheAttach(FileHandle file);
/* TRUE: the file write failed */
Boolean OutputCacheWrite(DBCache *c, const void *data, word bytes);
Boolean OutputCacheFlush(DBCache *c);
void OutputCacheDestroy(DBCache *c);
DBCache *InputCacheAttach(FileHandle file);
/* TRUE: end of file or error (*ch is DB_EOF at the end); ThreadGetError
 * has the error of a read that failed */
Boolean InputCacheGetChar(DBCache *c, word *ch);
void InputCacheUnGetChar(DBCache *c);
void InputCacheDestroy(DBCache *c);

/* the default name of field number n (from 0): "Field" and a number in
 * dest, at most max characters and the null */
void GetDefaultFieldName(char *dest, word max, word n);

#endif
