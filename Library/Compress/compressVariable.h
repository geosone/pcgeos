/*
 * compressVariable.h -- the state of one compression (after
 * compressVariable.def).
 *
 * Port32 (Port32/ABI.md section 13bd): the asm kept this state in
 * idata, so one semaphore (DecompSem) let only one client compress or
 * decompress at a time.  Here it is a structure of the call, which the
 * PKWARE code passes to the read and write routines (the "param" of
 * pklib.h); calls do not wait for each other and no semaphore is needed.
 */
#ifndef COMPRESSVARIABLE_H
#define COMPRESSVARIABLE_H

#include <geos.h>
#include <file.h>
#include <compress.h>

typedef struct {
    CompLibFlags	CS_flags;	/* source and destination (CurFlags) */
    const byte		*CS_sourceBuffer;	/* if reading from a buffer */
    byte		*CS_destBuffer;		/* if writing to a buffer */
    FileHandle		CS_sourceFile;	/* if reading from a file */
    FileHandle		CS_destFile;	/* if writing to a file */
    word		CS_bytesTotal;	/* what is left of the source buffer */
    word		CS_bytesWritten;	/* written out so far */
    unsigned int	CS_compressType;	/* binary or ASCII */
    unsigned int	CS_dictionarySize;	/* for implode */
} CompressState;

/* compressIO.c: the routines the PKWARE code reads and writes through */
extern unsigned int ReadData(char *buf, unsigned int *size, void *param);
extern void WriteData(char *buf, unsigned int *size, void *param);

#endif
