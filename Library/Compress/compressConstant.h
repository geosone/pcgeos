/*
 * compressConstant.h -- the constants of the compression library (after
 * compressConstant.def).
 */
#ifndef COMPRESSCONSTANT_H
#define COMPRESSCONSTANT_H

#include "pklib.h"

/*
 * The work buffers of the PKWARE Data Compression Library: the asm used
 * the sizes of the 16-bit build (12596 to decompress, 36312 to
 * compress); the structures of the 32-bit build (pklib.h, int is 32 bits)
 * are larger, so their sizes are taken.
 */
#define PK_DECOMPRESS_BUFFER	sizeof(TDcmpStruct)
#define PK_COMPRESS_BUFFER	sizeof(TCmpStruct)

#define PK_CMP_BINARY		CMP_BINARY	/* compression types */
#define PK_CMP_ASCII		CMP_ASCII

#define PK_DICT_SIZE		CMP_IMPLODE_DICT_SIZE3	/* 4096 */

/* PKZipError: what implode and explode return */
typedef enum {
    PKZE_NO_ERROR = CMP_NO_ERROR,
    PKZE_INVALID_DICTSIZE = CMP_INVALID_DICTSIZE,
    PKZE_INVALID_MODE = CMP_INVALID_MODE,
    PKZE_BAD_DATA = CMP_BAD_DATA,
    PKZE_ABORT = CMP_ABORT
} PKZipError;

#define COMPRESS_ERROR		-1	/* (FatalErrors: no C numbers yet) */

#endif
