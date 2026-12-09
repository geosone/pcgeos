/***********************************************************************
 *
 *	Copyright (c) 1997 New Deal, Inc. -- All Rights Reserved
 *
 * PROJECT:	PC GEOS
 * MODULE:	Shell Library
 * FILE:	shell.h
 *
 * AUTHOR:	Martin Turon, Dec  17, 1997
 *
 * REVISION HISTORY:
 *	Name	Date		Description
 *	----	----		-----------
 *	martin	12/17/1997	Initial version
 *
 * DESCRIPTION:
 *	This file defines structures and routines 
 *	for the Shell Library.
 *
 * RCS STAMP:		
 *	$Id$
 *
 ***********************************************************************/

#ifndef _SHELL_H_
#define _SHELL_H_

/*-------------------------------------------------------*/
/* 	Types, Constants & Structures			 */
/*-------------------------------------------------------*/

/*-------------------------------------------------------*/
/*	SHELL BUFFER STRUCTURES and CONSTANTS		 */
/*-------------------------------------------------------*/
#define 	SHELL_BUFFER_MAX_LINE_LENGTH	500

/*-------------------------------------------------------*
 *  The ShellBuffer is essentially a memory block        *
 *   with a ShellBuffer structure as its header.         *
 *   The portion of the file that is desired to be read  *
 *   is copied into the SB_buffer offset.                *
 *   Future expansions: add linkage for multiple blocks. *
 *-------------------------------------------------------*/
#ifdef GEOS_PORT32
/* Port32: the offsets are from the start of the block (as the asm's near
 * pointers): the block may move while it is unlocked.  SB_nextLine at
 * SHELL_BUFFER_HEADER_SIZE + SHELL_BUFFER_MAX_LINE_LENGTH (past the
 * buffer) means that nothing was read yet. */
typedef struct {
	FileHandle		 SB_fileHandle;
	MemHandle		 SB_bufferHandle;
	word			 SB_offset;	/* the current line */
	word			 SB_nextLine;	/* may be cut off */
	word			 SB_bufferEnd;	/* after the last char read */
	char			 SB_buffer[SHELL_BUFFER_MAX_LINE_LENGTH];
} ShellBuffer;
#include <stddef.h>
#define SHELL_BUFFER_HEADER_SIZE ((word) offsetof(ShellBuffer, SB_buffer))
#else
typedef struct {
	FileHandle		 SB_fileHandle;
	MemHandle  	         SB_bufferHandle;  /* MemHandle.ShellBuffer */
	char _near		*SB_offset;
	char _near		*SB_nextLine;
	char _near		*SB_bufferEnd;
  /*
 SB_buffer		char	SHELL_BUFFER_MAX_LINE_LENGTH dup (??)
 */
} ShellBuffer;
#endif

/*-------------------------------------------------------*/
/* 	Structures for dealing with Error Dialogs	 */
/*-------------------------------------------------------*/
typedef	enum ByteEnum {
	REEST_NONE,
	REEST_FPTR,
	REEST_HPTR,
	REEST_OPTR
} ReportErrorExtraStringType;

typedef ByteFlags ReportErrorFlags; 
#define REF_GENERIC_ERROR_AVAILABLE	0x01

typedef WordFlags ErrorTableEntryFlags; 
#define ETF_SHOW_EXTRA_STRING		0x8000
#define ETF_NO_CANCEL			0x4000
#define ETF_NOTICE			0x2000
#define ETF_PROMPT			0x1000
#define ETF_SYS_MODAL			0x0800

typedef struct {
	word 			ETE_error;	
	optr  		        ETE_string;    /* optr.char */	
	ErrorTableEntryFlags	ETE_flags;	
} ErrorTableEntry;

#define ERROR_TABLE_LAST_ENTRY	 -1
#define REPORT_GENERIC_NO_STRING (REF_GENERIC_ERROR_AVAILABLE << 8)+REEST_NONE
#define REPORT_GENERIC_FPTR 	 (REF_GENERIC_ERROR_AVAILABLE << 8)+REEST_FPTR
#define REPORT_GENERIC_HPTR 	 (REF_GENERIC_ERROR_AVAILABLE << 8)+REEST_HPTR
#define REPORT_GENERIC_OPTR 	 (REF_GENERIC_ERROR_AVAILABLE << 8)+REEST_OPTR

/*-------------------------------------------------------*/
/* 	Structures for dealing with paths	         */
/*-------------------------------------------------------*/
typedef struct {
	MemHandle        PB_handle;    // hptr.PathBuffer */	
	PathName         PB_path;
} PathBuffer;

typedef struct {
	MemHandle        PB2_handle;   /* hptr.PathBuffer2 */
	PathName         PB2_path1;
	PathName         PB2_path2;
} PathBuffer2;

/*-------------------------------------------------------*/
/* 	Structures for dealing with tokens and icons     */
/*-------------------------------------------------------*/
typedef struct {
	TokenChars     TM_token;	
	optr           TM_moniker;	/* pointer to MonikerList */
} TokenMoniker;

#define TOKEN_MONIKER_END_OF_LIST	-1

typedef WordFlags ShellDefineTokenFlags;
#define SDTF_FORCE_OVERWRITE    0x8000	/* define every token in list,
					   even if they already exist */
#define	SDTF_CALLBACK_DEFINED   0x4000	/* call a callback routine for
					   each token defined */
#define	SDTF_CALLBACK_PROCESSED 0x2000 	/* call a callback routine for
					   each token processed */

typedef	struct {
	word             ILTH_tableSize;       /* size of icon lookup table */
  /*    GeodeToken label ILTH_table;           (start of table) */
} IconLookupTableHeader;


/*-------------------------------------------------------*/
/* 	Structures for dealing with DirInfo files	 */
/*-------------------------------------------------------*/
/*
 * The DIRINFO.VM file exists in every directory which needs to
 * remember something special about itself.  It was created as a place
 * to store position information of icons, but other information could
 * be added easily.
 * - Add information about the folder 
 *	(color, placement, type) in DirInfoFileHeader 
 * - Add information about individual files in DirInfoFileEntry
 *
 * Note: Since DIRINFO.VM could potentially exist in EVERY directy,
 * 	avoid using/creating it if at all possible.
 *	If no DIRINFO.VM file is found, the Desktop will assume DOS
 *	order, and none will be created. 
 *
 * What follows are the structures that are contained in the map block
 * of the DIRINFO.VM file.  It consists of a header containing window
 * (folder) specific information, and a pointer to a chunk array of
 * file (icon) specific information. 
 *-------------------------------------------------------*/

#define DIRINFO_PROTOCOL_NUM  4
	/* protocol number of dirinfo file  */
        /* major revision number of library */
        /* should correspond: N.0.32.238    */
	/* updated to 4 to add DIFH_displayOptions - 12/24/98 */

#ifdef GEOS_PORT32
/*
 * Port32: DIRINFO.VM is a DOS16 file on every host (Port32/ABI.md section
 * 13bv).  The map block is an LMem block: the kernel writes its
 * LMemBlockHeader in the 16 bytes of DOS16 (20 in memory) and the rest
 * of the header as it is, so the rest is packed to the DOS16 offsets.
 * DIFH_posArray is the chunk handle of the file (LMEM_DOS16_DELTA lower
 * than in memory): ShellDirInfoPosArray gives the one in memory.
 */
#if defined(__WATCOMC__)
#pragma pack(push, 1)
#endif
typedef struct GEOS_PACKED {
	LMemBlockHeader         DIFH_header;
	byte                    DIFH_protocol;
	word                    DIFH_posArray;	/* file chunk handle */
	SpecWinSizePair         DIFH_winSize;
	SpecWinSizePair         DIFH_winPosition;
	dword			DIFH_displayOptions;
} DirInfoFileHeader;
#if defined(__WATCOMC__)
#pragma pack(pop)
#endif
GEOS_DOS16_SIZE(DirInfoFileHeader, 16 + 15 + 4);

#define SHELL_LMEM_DOS16_DELTA	((word) (sizeof(LMemBlockHeader) - 16))
#define ShellDirInfoPosArray(hdr) \
	((ChunkHandle) ((hdr)->DIFH_posArray + SHELL_LMEM_DOS16_DELTA))
#define ShellDirInfoSetPosArray(hdr, ch) \
	((hdr)->DIFH_posArray = (word) ((ch) - SHELL_LMEM_DOS16_DELTA))

typedef ByteFlags DirInfoFileEntryFlags;
#define  DIFEF_PERCENTAGE   0x01

#if defined(__WATCOMC__)
#pragma pack(push, 1)
#endif
typedef	struct GEOS_PACKED {
	Point                 DIFE_position; /* top left corner of bounding */
					     /* box of this icon            */
	DirInfoFileEntryFlags DIFE_flags;
	FileID                DIFE_fileID;   /* Identifier for this file,   */
	                                     /* unique within the directory */
} DirInfoFileEntry;
#if defined(__WATCOMC__)
#pragma pack(pop)
#endif
GEOS_DOS16_SIZE(DirInfoFileEntry, 9);
#else
typedef struct {
	LMemBlockHeader         DIFH_header;		
	byte                    DIFH_protocol;
	                               /* protocol number of the dirinfo file
  					* If any changes are made to the
					* format of the dirinfo file,
					* this number must be updated,
					* so old versions will be delt
					* with correctly.
					*/
	byte                    DIFH_posArray;	/* lptr to array of info */ 

	SpecWinSizePair         DIFH_winSize;		
	SpecWinSizePair         DIFH_winPosition;	
	dword			DIFH_displayOptions;
} DirInfoFileHeader;

typedef ByteFlags DirInfoFileEntryFlags;
#define  DIFEF_PERCENTAGE   0x01



typedef	struct {
	Point                 DIFE_position; /* top left corner of bounding */
					     /* box of this icon            */
	DirInfoFileEntryFlags DIFE_flags;	
	FileID                DIFE_fileID;   /* Identifier for this file,   */
	                                     /* unique within the directory */

} DirInfoFileEntry;
#endif




/*-------------------------------------------------------*/
/*		SHELL ROUTINES                           */
/*-------------------------------------------------------*/

/*-------------------------------------------------------*/
/*		File Module Routines                     */
/*-------------------------------------------------------*/
/*
global	ShellSetObjectType:far
global	ShellGetObjectType:far
global	ShellSetToken:far
global	ShellGetToken:far
global 	ShellSetFileHeaderFlags:far
global	ShellPushToRoot:far
global	ShellGetFileHeaderFlags:far
global	ShellDropFinalComponent:far
*/

/*-------------------------------------------------------*/
/*		Util Module Routines                     */
/*-------------------------------------------------------*/
/*
global	ShellBuildFullFilename:far
global	ShellCombineFileAndPath:far
global	FileComparePathsEvalLinks:far
global 	ShellAllocPathBuffer:far
global	ShellAlloc2PathBuffers:far
global  ShellFreePathBuffer:far
*/

/*-------------------------------------------------------*/
/*		Icon Module Routines                     */
/*-------------------------------------------------------*/
/*
global	ShellLoadMoniker:far
global	ShellDefineTokens:far
*/

/*-------------------------------------------------------*/
/*		DirInfo Module Routines                  */
/*-------------------------------------------------------*/
/*
global	ShellCreateDirInfo:far
global	ShellOpenDirInfo:far
global	ShellOpenDirInfoRW:far
global	ShellCloseDirInfo:far
global	ShellSearchDirInfo:far
global	ShellSetPosition:far
global	ShellGetPosition:far
global	ECCheckDirInfo:far
*/

/*-------------------------------------------------------*/
/*		Dialog Module Routines                   */
/*-------------------------------------------------------*/
/*
global	ShellReportError:far
*/


extern void  _pascal  
ShellReportFileError(FileError error, TCHAR *filename);


/*-------------------------------------------------------*/
/*		FQT Module Routines (FileQuickTransfer)  */
/*-------------------------------------------------------*/
/*
global	ShellGetTrueDiskHandleFromFQT:far
global	ShellGetRemoteFlagFromFQT:far
*/

/*-------------------------------------------------------*/
/*		HugeFile Module Routines                 */
/*-------------------------------------------------------*/
/*
global	ShellBufferOpen:far
global	ShellBufferClose:far
global	ShellBufferReadLine:far
global	ShellBufferReadNLines:far
global	ShellBufferLock:far
global	ShellBufferUnlock:far
*/

#ifdef GEOS_PORT32
#include <token.h>
#include <file.h>
/*-------------------------------------------------------*/
/*	Port32: the routines in C (Port32/ABI.md 13bv)   */
/*-------------------------------------------------------*/
/* The asm passed registers and returned errors in the carry; here an
 * error is the result (FileError, VMStatus; 0: none) and results go to
 * the pointers. */

/* File */
extern FileError ShellSetObjectType(const TCHAR *file, word type);
extern FileError ShellGetObjectType(const TCHAR *file, word *type);
extern FileError ShellSetToken(const TCHAR *file, const GeodeToken *token);
extern FileError ShellGetToken(const TCHAR *file, GeodeToken *token);
/* file NULL: the open file fh */
extern FileError ShellSetFileHeaderFlags(const TCHAR *file, FileHandle fh,
					 GeosFileHeaderFlags set,
					 GeosFileHeaderFlags clear,
					 GeosFileHeaderFlags *old);
extern FileError ShellGetFileHeaderFlags(const TCHAR *file,
					 GeosFileHeaderFlags *flags);
/* FilePushDir, then (disk nonzero) to the root of disk; after an error
 * the directory is popped again */
extern FileError ShellPushToRoot(DiskHandle disk);
/* TRUE if path has no final component ("" or "\") */
extern Boolean ShellDropFinalComponent(TCHAR *path);

/* Util */
/* a PathName chunk with the full path of file in *block (0: a new LMem
 * block), unlocked; 0 on an error; the disk in *disk */
extern ChunkHandle ShellBuildFullFilename(const TCHAR *file,
					  MemHandle *block, DiskHandle *disk);
extern void ShellCombineFileAndPath(TCHAR *path, const TCHAR *file);
/* PCT_ERROR or the FileError if the links of a path cannot be followed */
extern FileError FileComparePathsEvalLinks(DiskHandle disk1,
					   const TCHAR *path1,
					   DiskHandle disk2,
					   const TCHAR *path2,
					   PathCompareType *result);
/* locked blocks (PB_handle, PB2_handle); ShellFreePathBuffer frees */
extern PathBuffer *ShellAllocPathBuffer(void);
extern PathBuffer2 *ShellAlloc2PathBuffers(void);
extern void ShellFreePathBuffer(void *buffer);

/* Icon */
/* the icon moniker of token in a new LMem block (the caller frees it);
 * NullOptr if there is none */
extern optr ShellLoadMoniker(const GeodeToken *token);
typedef void ShellDefineTokensCallback(const GeodeToken *token,
				       optr moniker);
/* list ends with a TM_token[0] of TOKEN_MONIKER_END_OF_LIST */
extern void ShellDefineTokens(const TokenMoniker *list,
			      ShellDefineTokenFlags flags,
			      ManufacturerID manufID, TokenFlags tokenFlags,
			      ShellDefineTokensCallback *callback);

/* DirInfo: the open file, the locked map block and its array */
typedef struct {
	VMFileHandle	SDI_file;
	MemHandle	SDI_block;	/* locked */
	optr		SDI_array;	/* the DirInfoFileEntry array */
} ShellDirInfo;
typedef enum {
	SDIR_OK,
	SDIR_NONE,	/* no dirinfo file, or an old one */
	SDIR_ERROR	/* *status: the VMStatus */
} ShellDirInfoResult;
extern ShellDirInfoResult ShellCreateDirInfo(const TCHAR *name,
					     ShellDirInfo *di,
					     word *status);
extern ShellDirInfoResult ShellOpenDirInfo(const TCHAR *name,
					   ShellDirInfo *di, word *status);
extern ShellDirInfoResult ShellOpenDirInfoRW(const TCHAR *name,
					     ShellDirInfo *di,
					     word *status);
extern Boolean ShellCloseDirInfo(const ShellDirInfo *di);
/* TRUE if found: its position and flags */
extern Boolean ShellSearchDirInfo(optr array, FileID id, Point *pos,
				  DirInfoFileEntryFlags *flags);
/* never worked (a fatal error in the asm) */
extern void ShellSetPosition(void);
extern void ShellGetPosition(void);
extern void ECCheckDirInfo(optr array);

/* Dialog */
/* the extra string: REEST_FPTR str, REEST_HPTR the block of strOptr's
 * handle, REEST_OPTR strOptr (both freed after); generic (NULL: none)
 * if the table has no entry; TRUE if reported */
extern Boolean ShellReportError(word error, const ErrorTableEntry *table,
				const ErrorTableEntry *generic,
				ReportErrorExtraStringType type,
				const TCHAR *str, optr strOptr);
/* ShellReportFileError above: filename NULL for none */

/* FQT: fqt is a locked FileQuickTransferHeader (fmtool.goh) */
extern FileError ShellGetTrueDiskHandleFromFQT(const void *fqt,
					       DiskHandle *disk);
extern Boolean ShellGetRemoteFlagFromFQT(const void *fqt);

/* Buffer */
extern ShellBuffer *ShellBufferOpen(const TCHAR *file,
				    FileAccessFlags flags, FileError *err);
extern FileError ShellBufferClose(ShellBuffer *sb);
/* TRUE if fewer than n complete lines (CR-LF) were read (the end, or a
 * line longer than the buffer); *line: the first, *read the lines,
 * *bytes their bytes */
extern Boolean ShellBufferReadNLines(ShellBuffer *sb, word n, char **line,
				     word *read, word *bytes);
extern Boolean ShellBufferReadLine(ShellBuffer *sb, char **line);
extern ShellBuffer *ShellBufferLock(MemHandle h);
extern MemHandle ShellBufferUnlock(ShellBuffer *sb);
#endif

#endif



