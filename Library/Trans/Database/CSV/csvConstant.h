/*
 * csvConstant.h -- after csvConstant.def (and csvGlobal.def): what the
 * files of the CSV translation library share (Port32, C).  No DBCS.
 */
#ifndef CSVCONSTANT_H
#define CSVCONSTANT_H

#include <geos.h>
#include "dbCommon.h"

/* ImpexStackFrame: the state of an import or an export, which the
 * routines of the asm shared in the stack frame of TransImport and
 * TransExport (.enter inherit) */
typedef struct {
    word	fieldBlockSize;		/* size of the field data block */
    byte	*fieldBlock;		/* the field data block */
    word	sizeFieldData;		/* size of cell data (with the null) */
    DBCache	*cache;			/* the cache of the source or output */
    word	rowNumber;		/* row of the current cell data */
    word	colNumber;		/* column of the current cell data */
    word	highestNumFields;	/* number of fields in biggest record */
    word	curNumFields;		/* number of fields in the record */
    word	numSourceFields;	/* number of fields in source record */
    word	numRecords;		/* number of records */
    Boolean	endOfLine;		/* end of line flag */
    Boolean	endOfFile;		/* end of file flag */
    MemHandle	mapBlock;		/* map list data block */
    Boolean	quoteFlag;		/* field data has a quote or a comma */
    word	*fieldSizes;		/* the field size block (words) */
    word	numFieldSizes;
    word	curField;		/* current field number */
    dword	entryPos;		/* entry position for the data array */
} ImpexStackFrame;

/* CellCommon of ssheet.def (what a CT_TEXT cell has before its text) */
#define CSV_CELL_COMMON_SIZE	12
#define CSV_CC_TYPE		4
#define CSV_CT_TEXT		0
#define CSV_CT_CONSTANT		2

/* FieldInfoBlock of ffile.def (DOS16 bytes) */
typedef struct __attribute__((packed)) {
    byte	fieldNum;
    char	fieldName[41];		/* MAX_FIELD_NAME_LENGTH + 1 */
    byte	fieldType;		/* FDT_GENERAL_TEXT */
    word	fieldSize;
    byte	minValue[10];
    byte	maxValue[10];
} CSVFieldInfoBlock;
#define CSV_MAX_FIELD_NAME_LENGTH	40

#define SIZE_FIELD_SIZE_BLOCK	512
#define MAX_NUM_FIELDS		256
#define MAX_CELL_TEXT_LENGTH_	254	/* SBCS MAX_CELL_TEXT_LENGTH */
#define MAX_TEXT_FIELD_LENGTH	((MAX_CELL_TEXT_LENGTH_ + 1) + CSV_CELL_COMMON_SIZE)
#define MAX_FIELD_SIZE		4096
#define FIELD_BLOCK_SIZE	1024
#define CR			13
#define LF			10
#define ENDFILE			26	/* end of file character */
#define READ_WRITE_BLOCK_SIZE	4000

#endif
