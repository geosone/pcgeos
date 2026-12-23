/*
 * dbase4Constant.h -- after dbase4Constant.def and dbase4Global.def: the
 * constants and structures of the dBase IV translation library.
 *
 * The stack frame the asm routines shared (ImpexStackFrame, `.enter
 * inherit') is the ImpexStackFrame here, the pieces of the dBase file
 * (DBaseHeader, FieldDescriptor) are read byte by byte (a dBase file
 * is little endian and has no alignment); the SSMetaStruc of the import
 * is in the caller's frame.
 */
#ifndef DBASE3CONSTANT_H
#define DBASE3CONSTANT_H

#include <geos.h>
#include "dbCommon.h"

#define DBASE4_NO_MEMO		0x03
#define DBASE4_MEMO		0x8b
#define DBASE4_MDX		0x43

#define LAST_UPDATE		3
#define RESERVED1		20
#define RESERVED2		14
#define FIELD_NAME_SIZE		11
#define FIELD_DATA_ADDR		4

/* DBaseHeader: the version, the date of the last update (3), the number of
 * records (dword), the size of the header, the size of a record, 20
 * reserved bytes */
#define DBASE_HEADER_SIZE	32
#define DBH_HEADER_SIZE_OFFSET	8
/* FieldDescriptor: the name (11), the type, the address (4), the size, the
 * decimal count, 14 reserved bytes */
#define FIELD_DESCRIPTOR_SIZE	32
#define FD_TYPE_OFFSET		11
#define FD_SIZE_OFFSET		16
#define FD_DEC_OFFSET		17

#define DATE_FIELD_SIZE		8
#define DATE_YEAR_SIZE		4
#define LOGIC_FIELD_SIZE	32
#define TEXT_FIELD_SIZE		254
#define DEFAULT_FIELD_WIDTH	10
#define FIELD_WIDTH_ADJUSTMENT	5
#define DEFAULT_DECIMAL_OFFSET	2
#define MAX_NUM_FIELDS		128
#define MAX_FIELD_SIZE		4096
#define FIELD_BLOCK_SIZE	1024
#define CR			13
#define LF			10
#define SPACE			32
#define ASTERISK		42
#define CELL_COMMON_SIZE	12	/* CellCommon (ssheet.def) */
#define CC_TYPE_OFFSET		4
#define CT_TEXT_			0
#define CT_CONSTANT_		2

/* FieldHeaderInfo: the type and the length of a field of the file, kept
 * for the records */
typedef struct {
    byte	type;
    word	length;
} FieldHeaderInfo;

/* FieldInfoBlock (ffile.def) as the transfer item has it: 65 bytes */
typedef struct __attribute__((packed)) {
    byte	fieldNum;
    char	fieldName[41];
    byte	fieldType;		/* FieldDataType */
    word	fieldSize;
    byte	minValue[10];		/* a FloatNum */
    byte	maxValue[10];
} DBFieldInfoBlock;
#define FDT_GENERAL_TEXT_	0
#define FDT_INTEGER_		2
#define FDT_REAL_		3
#define FDT_DATE_		4

typedef struct {
    byte	*fieldBlock;		/* the field data block */
    word	sizeFieldData;		/* size of cell data */
    DBCache	*cache;			/* the cache of the source or output */
    word	curRecord;		/* row of the current cell data */
    word	curNumFields;		/* current column number */
    dword	numRecords;
    word	numFields;
    word	mappedNumFields;
    MemHandle	mapBlock;
    word	headerSize;
    word	curHeaderSize;
    word	recordSize;
    word	curRecSize;
    FieldHeaderInfo fieldInfo[MAX_NUM_FIELDS];
    word	fieldLength;
    byte	fieldType;
    dword	entryPos;
    word	numSourceFields;	/* number of fields (columns) of the source */
    word	rowNumber;
    word	colNumber;
    Boolean	endOfLine;
    Boolean	endOfFile;
    Boolean	emptyField;
} ImpexStackFrame;

#endif
