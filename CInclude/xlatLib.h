/*****************************************************************************

	Copyright (c) GeoWorks 1992 -- All Rights Reserved

PROJECT:	PC/GEOS
MODULE:		Translation Libraries
FILE:		xlatLib.h

AUTHOR:		Jenny Greenwood, 2 January 1992

REVISION HISTORY:
		Name	Date		Description
		----	----		-----------
		Jenny	1/92		Initial version

DESCRIPTION:
	Definitions for translation libraries written in C.

	$Id: xlatLib.h,v 1.1 97/04/04 15:59:23 newdeal Exp $

*****************************************************************************/

#ifndef __XLATLIB_H
#define __XLATLIB_H

#include <file.h>
#include <vm.h>
#include <geode.h>
#include <geoworks.h>

/*
 * A translation library's TransImport, TransExport, and TransGetFormat
 * routines must return values of type TransError to Impex. If the
 * library is returning TE_CUSTOM, it must also return the handle of
 * a custom error message.
 */

typedef enum  {
    TE_NO_ERROR,	       	/* No error */
    TE_ERROR,	    	    	/* General error */
    TE_INVALID_FORMAT,	    	/* Format is invalid */
    TE_IMPORT_NOT_SUPPORTED,   	/* Format is not supported for export */
    TE_EXPORT_NOT_SUPPORTED,    /* Format is not supported for export */
    TE_IMPORT_ERROR,    	/* General error during import */
    TE_EXPORT_ERROR,    	/* General error during export */
    TE_FILE_ERROR,    	    	/* Generic file error */
    TE_DISK_FULL,    	    	/* The disk is full */
    TE_FILE_OPEN,    	    	/* Error in opening a file */
    TE_FILE_READ,    	    	/* Error in reading from a file */
    TE_FILE_WRITE,    	    	/* Error in writing to a file */
    TE_FILE_TOO_LARGE,	    	/* File is too large to process */
    TE_OUT_OF_MEMORY,	    	/* Insufficient memory for import/export */
    TE_METAFILE_CREATION_ERROR,	/* Error in creating the metafile */
    TE_EXPORT_FILE_EMPTY,	/* File to be exported is empty */
    TE_EXPORT_INVALID_CLIPBOARD_FORMAT, /* App Passed invalid ClipboardFormat*/
    TE_CUSTOM,	    	    	/* Custom error message */
    TE_NOTHING_TO_EXPORT	/* Empty document or nothing selected */
} TransError;

/*
 * All Impex routines callable from a translation library written in C
 * return a value of type TransErrorInfo to the library.
 */

typedef struct {
	TransError	transError;

	/* NOTE:
	 *   customMsgHandle will be valid only if transError is TE_CUSTOM.
	 */

#ifdef GEOS_PORT32
	MemHandle	customMsgHandle;	/* 32 bits on Port32 */
#else
	word		customMsgHandle;
#endif
} TransErrorInfo;

/*
 * Macros which operate on values of type TransErrorInfo:
 */

#define TRANS_ERROR_IS_NONE(val) ((val).transError == TE_NO_ERROR)
#define TRANS_ERROR_IS_CUSTOM(val) ((val).transError == TE_CUSTOM)
#define GET_TRANS_ERROR(val) ((val).transError)
#define GET_CUSTOM_MSG_HANDLE(val) ((val).customMsgHandle)


/* If a translation library's TransGetFormat routine cannot determine the
   file format, it returns NO_IDEA_FORMAT to Impex. */

#define NO_IDEA_FORMAT   -1

/*
 * An ImportFrame is passed to a translation library's TransImport routine.
 */
typedef struct {
    word IF_formatNumber;		/* number of format to be used */
    MemHandle IF_importOptions;		/* block handle of import options */
					/*  for translation library (=0 for */
    					/*  default) */
    FileHandle IF_sourceFile;		/* handle of source file */
    FileLongName IF_sourceFileName;	/* source file name */
    PathName IF_sourcePathName;		/* source file path */
    DiskHandle IF_sourcePathDisk;	/* disk handle for source path */
    VMFileHandle IF_transferVMFile;	/* handle of VM file in which to */
					/*  allocate transfer format */
} ImportFrame;

/*
 * An ExportFrame is passed to a translation library's TransExport routine.
 */
typedef struct {
    word EF_formatNumber;		/* number of format to be used */
    MemHandle EF_exportOptions;		/* block handle of export options */
					/*  for translation library (=0 for */
    					/*  default) */
    FileHandle EF_outputFile;		/* handle of output file */
    FileLongName EF_outputFileName;	/* output file name */
    PathName EF_outputPathName;		/* output file path */
    DiskHandle EF_outputPathDisk;	/* disk handle for output path */
    VMFileHandle EF_transferVMFile;	/* handle of VM file containing */
					/*  transfer format */
    VMChain EF_transferVMChain;		/* VM chain containing transfer */
    ManufacturerID EF_manufacturerID;	/* word MANUFACTURER_ID_GEOWORKS */
    ClipboardItemFormat EF_clipboardFormat;
					/* word: can be: */
    					/*	 CIF_TEXT */
					/*	 CIF_GRAPHICS_STRING */
					/*	 CIF_BITMAP */
					/*	 and ??? */
					/*  format to export */
} ExportFrame;

#ifdef GEOS_PORT32
/*****************************************************************************
 *	Port32: the interface between impex and a translation library
 *	(Include/Internal/xlatLib.def).  Port32/ABI.md, the impex section.
 *
 * The asm passed registers to the TransRoutine entries; on Port32 impex
 * gets each one with ProcGetLibraryEntry(library, TR_...) and calls it
 * as a C function of the type below.  ImportFrame and ExportFrame are
 * memory-only (host layout).
 *****************************************************************************/

#include <object.h>

/* the protocol of a translation library (PROTOCONST = XLATLIB) */
#define XLATLIB_PROTO_MAJOR	4
#define XLATLIB_PROTO_MINOR	0

/* TransRoutine: the entry numbers every translation library has, in this
 * order (its 32.gp exports them first); library-specific ones follow */
typedef word TransRoutine;
#define TR_GET_IMPORT_UI	0
#define TR_GET_EXPORT_UI	1
#define TR_INIT_IMPORT_UI	2
#define TR_INIT_EXPORT_UI	3
#define TR_GET_IMPORT_OPTIONS	4
#define TR_GET_EXPORT_OPTIONS	5
#define TR_IMPORT		6
#define TR_EXPORT		7
#define TR_GET_FORMAT		8

/*
 * TR_GET_IMPORT_UI, TR_GET_EXPORT_UI: the root of the UI tree for the
 * format (cx), unrelocated as the library holds it; impex duplicates its
 * block.  NullOptr: no UI.  *superclass receives the class impex uses as
 * the variant superclass of the controller (a subclass of GenControlClass
 * that intercepts ImportExportClass messages), or NULL (the asm: bx:ax).
 * Impex always passes a valid superclass pointer.
 */
typedef optr TransGetUIRoutine(word formatNumber, ClassStruct **superclass);

/* TR_INIT_IMPORT_UI, TR_INIT_EXPORT_UI: initialize the duplicated tree
 * (the asm: ^lcx:dx); called only if TR_GET_..._UI returned a tree */
typedef void TransInitUIRoutine(optr ui);

/* TR_GET_IMPORT_OPTIONS, TR_GET_EXPORT_OPTIONS: the block of options the
 * user chose in the duplicated UI block (0: no UI), 0 for none; it goes
 * to TransImport/TransExport in IF_importOptions/EF_exportOptions and is
 * freed by impex (the asm: cx = format, dx = UI block in, dx out) */
typedef MemHandle TransGetOptionsRoutine(word formatNumber, MemHandle ui);

/* TR_IMPORT: what the asm returned in registers besides the TransError */
typedef struct {
    VMChain		TIR_transferVMChain;	/* dx:cx */
    ClipboardItemFormat	TIR_clipboardFormat;	/* bx (no error) */
    ManufacturerID	TIR_manufacturerID;	/* si */
    MemHandle		TIR_customMsg;		/* bx if TE_CUSTOM */
} TransImportResult;
typedef TransError TransImportRoutine(ImportFrame *frame,
				      TransImportResult *result);

/* TR_EXPORT: *customMsg receives the error text block if TE_CUSTOM */
typedef TransError TransExportRoutine(ExportFrame *frame,
				      MemHandle *customMsg);

/* TR_GET_FORMAT: the file is positioned at its start; *formatNumber
 * receives the format or NO_IDEA_FORMAT (also on an error) */
typedef TransError TransGetFormatRoutine(FileHandle file,
					 word *formatNumber);

/*
 * Routines of a metafile library called through ImpexImportFromMetafile
 * and ImpexExportToMetafile (the entry number is the caller's).  data is
 * what the caller passed (the asm: ds, si).
 */
typedef TransError MetafileImportRoutine(FileHandle metafile,
					 VMFileHandle xferFile, void *data,
					 VMChain *xferFormat,
					 MemHandle *customMsg);
typedef TransError MetafileExportRoutine(VMChain xferFormat,
					 VMFileHandle xferFile,
					 FileHandle metafile, void *data,
					 MemHandle *customMsg);

/* ImpexFormatInfo: what a format can do */
typedef WordFlags ImpexFormatInfo;
#define IFI_IMPORT_CAPABLE	0x8000
#define IFI_EXPORT_CAPABLE	0x4000

/*
 * The description of a translation library, which impex reads to list
 * its formats.  The asm put a TranslationLibraryHeader right before the
 * library's entry routine and impex read it from the geode file; a
 * Port32 geode file is a host module, so a translation library defines
 * the variable TransLibraryHeader and exports it in its 32.gp (after the
 * TransRoutine entries and its own): impex loads the library and finds
 * the variable by that name.
 *
 * TLH_stringsResource is the number of the library's lmem resource of
 * format strings (__goc_rs_<chunk> of goc), TLH_formatTable a chunk in it
 * (GOCR_SCHUNK) holding TLH_numberOfFormats ImpexFormatGeodeInfo (the
 * asm: right after the block's LMemBlockHeader, TLMBH_stringHandleTable).
 */
#define TLH_VALID_0		'O'
#define TLH_VALID_1		'K'
typedef char TLHeaderMarker[2];

typedef struct {
    ChunkHandle		IFGI_headerString;	/* name of the format */
    ChunkHandle		IFGI_fileSpecString;	/* its file mask */
    optr		IFGI_importUI;	/* unrelocated; impex tests != 0 */
    optr		IFGI_exportUI;	/* unrelocated; impex tests != 0 */
    ImpexFormatInfo	IFGI_formatInfo;
} ImpexFormatGeodeInfo;

typedef struct {
    TLHeaderMarker	TLH_validHeaderMarker;	/* "OK" */
    word		TLH_stringsResource;
    ChunkHandle		TLH_formatTable;	/* Port32 */
    word		TLH_numberOfFormats;
    word		TLH_dataClass;		/* ImpexDataClasses */
    TLHeaderMarker	TLH_validHeaderMarker2;	/* "OK" */
} TranslationLibraryHeader;

#define TRANS_LIBRARY_HEADER_NAME	"TransLibraryHeader"
extern const TranslationLibraryHeader TransLibraryHeader;

#endif /* GEOS_PORT32 */

#endif
