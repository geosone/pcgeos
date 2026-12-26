/*
 * fileddInt.h -- the File Data Driver in C (after fileddConstant.def and
 * fileddVariable.def; Port32/ABI.md 13gl).
 *
 * The body of a message is a file.  The reference of the library
 * (the mbox-ref) is a FileDDMboxRef in the chunk of the message: it holds
 * the name of the file and the saved data of its disk (DiskSave), so that
 * the file is found again when the disk is another one or the drive is
 * another then.  The reference of the application (the app-ref) is a
 * FileDDAppRef (CInclude/Mailbox/filedd.h): disk handle and file name.
 *
 * The wire format of the extended attributes the first block of a body
 * holds is that of the 16-bit build (an array of descriptors with the values
 * after them in the block), so that a 16-bit GEOS can receive them.
 */
#ifndef _FILEDDINT_H_
#define _FILEDDINT_H_

#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <disk.h>
#include <heap.h>
#include <lmem.h>
#include <thread.h>
#include <string.h>
#include <stdlib.h>
#include <geosdriver.h>
#include "mailboxInt.h"
#include <Mailbox/filedd.h>

/* the number of bytes of a block of the data (fileddConstant.def) */
#define FILE_DATA_DRIVER_BLOCK_SIZE	50

/* mbox-ref: the words as in the 16-bit build, then the file name (with
 * its null) and, at FMR_diskDataOffset, the saved disk */
typedef struct GEOS_PACKED {
    word	FMR_deleteAfterTransmit;
    word	FMR_diskDataOffset;
    word	FMR_diskDataLen;
    word	FMR_filenameLen;		/* including the null */
    /* char	FMR_filenameAndDiskData[] */
} FileDDMboxRef;
#define FMR_FILENAME(ref)	((const char *) (ref) + sizeof(FileDDMboxRef))

/* the state of a read: the file, and whether its attributes went */
typedef struct {
    FileHandle	FRS_fileHandle;
    Boolean	FRS_sentExtAttrs;
} FileDDReadState;

/* the state of a write: the file is made by the first block (the
 * attributes) */
typedef struct {
    FileHandle	FWS_fileHandle;
    DiskHandle	FWS_diskHandle;
    word	FWS_error;
    MemHandle	FWS_extAttrs;		/* a copy of the block; 0 if none */
    word	FWS_extAttrsCount;
    PathName	FWS_filename;
} FileDDWriteState;

/* one attribute in the wire format (FileExtAttrDesc of the 16-bit
 * build: the pointers are an offset in the block and a segment of 0) */
typedef struct GEOS_PACKED {
    word	WEA_attr;
    word	WEA_valueOffset;
    word	WEA_valueSegment;
    word	WEA_size;
    word	WEA_nameOffset;
    word	WEA_nameSegment;
} FileDDWireAttr;

extern const MBDDInfo DriverTable;

/* fileddUtils.c */
extern FileHandle FDDCreateInMailboxDir(char *path, FileCreateFlags flags,
					FileAttrs attrs, DiskHandle *disk);
extern word FDDFileDelete(DiskHandle disk, const char *path);
extern FileHandle FDDFileOpenWithDiskData(const FileDDMboxRef *ref,
					  FileAccessFlags flags);
extern word FDDFileSetExtAttributes(DiskHandle disk, const char *path,
				    MemHandle block, word count);
extern MemHandle FDDStateAlloc(word size);
extern void *FDDStateLock(MemHandle token);
extern void FDDStateFree(MemHandle token);

/* fileddBody.c */
extern Boolean FileDDStoreBody(DriverRegs *r);
extern Boolean FileDDDeleteBody(DriverRegs *r);
extern Boolean FileDDGetBody(DriverRegs *r);
extern Boolean FileDDBodySize(DriverRegs *r);
extern Boolean FileDDDoneWithBodyAndDelete(DriverRegs *r);
extern Boolean FileDDCheckIntegrity(DriverRegs *r);
extern Boolean FDDCheckIntegrityOf(const FileDDMboxRef *ref);

/* fileddRead.c */
extern Boolean FileDDReadInitialize(DriverRegs *r);
extern Boolean FileDDReadNextBlock(DriverRegs *r);
extern Boolean FileDDReadComplete(DriverRegs *r);

/* fileddWrite.c */
extern Boolean FileDDWriteInitialize(DriverRegs *r);
extern Boolean FileDDWriteNextBlock(DriverRegs *r);
extern Boolean FileDDWriteComplete(DriverRegs *r);
extern Boolean FileDDWriteCancel(DriverRegs *r);

#endif
