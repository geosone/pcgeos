/*
 * lotus123Constant.h -- after lotus123Constant.def and lotus123Macro.def:
 * the constants and structures of the Lotus 1-2-3 translation library.
 *
 * Port32: the stack frames the asm routines shared (ImportStackFrame,
 * ExportStackFrame, `.enter inherit') are the structures here, the
 * records of a Lotus file are read and written byte by byte (a Lotus
 * file is little endian and has no alignment), the cells of a transfer
 * item are built in byte buffers at the DOS16 offsets (CellCommon 12
 * bytes, CellFormula 25 bytes: ssheet.def, CInclude/ssheet.goh).  The
 * buffers of the asm that were blocks of the heap are malloc'd.  No
 * DBCS (the asm's Japanese parts are not here).
 */
#ifndef LOTUS123CONSTANT_H
#define LOTUS123CONSTANT_H

#include <geos.h>
#include <file.h>
#include <vm.h>
typedef WordFlags ClipboardItemFlags;	/* (Objects/clipbrd.goh) */
#include <ssmeta.h>
#include <xlatLib.h>
#include <math.h>
#include <parse.h>

#define FPSIZE_IEEE64	8

/* --- the caches (Shared/sharedCache.c, sharedCacheConstant.def) --- */

#define EOF_CHAR		0xff	/* InputCacheGetChar returns this */
#define MAX_CACHE_SIZE		3000

/* CacheInfoBlock, OutputCacheInfoBlock and InputCacheInfoBlock in one:
 * `size' is the number of bytes in buf that count, `offset' the next
 * one to store or to read */
typedef struct {
    FileHandle	file;
    word	size;
    word	offset;
    word	block;			/* the size of a block read */
    Boolean	eof;
    byte	*buf;
} LotusCache;

LotusCache *OutputCacheAttach(FileHandle file);
/* TRUE: the file write failed */
Boolean OutputCacheWrite(LotusCache *c, const void *data, word bytes);
Boolean OutputCacheFlush(LotusCache *c);
void OutputCacheDestroy(LotusCache *c);
LotusCache *InputCacheAttach(FileHandle file);
/* TRUE: end of file or error (*ch is EOF_CHAR at the end) */
Boolean InputCacheGetChar(LotusCache *c, word *ch);
void InputCacheUnGetChar(LotusCache *c);
void InputCacheDestroy(LotusCache *c);

/* --- the opcodes of a Lotus record (LotusOpCodes) --- */

#define CODE_BOF		0x00
#define CODE_EOF		0x01
#define CODE_CALC_MODE		0x02
#define CODE_CALC_ORDER		0x03
#define CODE_SPLIT		0x04
#define CODE_SYNC		0x05
#define CODE_RANGE		0x06
#define CODE_WINDOW1		0x07
#define CODE_COLW1		0x08
#define CODE_WINDOW2		0x09
#define CODE_COLW2		0x0a
#define CODE_NAME		0x0b
#define CODE_BLANK		0x0c
#define CODE_INTEGER		0x0d
#define CODE_NUMBER		0x0e
#define CODE_LABEL		0x0f
#define CODE_FORMULA		0x10
#define CODE_TABLE		0x18
#define CODE_QRANGE		0x19
#define CODE_PRANGE		0x1a
#define CODE_SRANGE		0x1b
#define CODE_FRANGE		0x1c
#define CODE_KRANGE		0x1d
#define CODE_HRANGE		0x20
#define CODE_KRANGE2		0x23
#define CODE_PROTEC		0x24
#define CODE_FOOTER		0x25
#define CODE_HEADER		0x26
#define CODE_SETUP		0x27
#define CODE_MARGINS		0x28
#define CODE_LABELFMT		0x29
#define CODE_TITLES		0x2a
#define CODE_GRAPH		0x2d
#define CODE_NGRAPH		0x2e
#define CODE_CALC_COUNT		0x2f
#define CODE_UNFORMATTED	0x30
#define CODE_CURSORW12		0x31
#define CODE_WINDOW		0x32
#define CODE_STRING		0x33
#define CODE_LOCK_PASSWORD	0x37
#define CODE_LOCKED		0x38
#define CODE_QUERY		0x3c
#define CODE_QUERYNAME		0x3d
#define CODE_PRINT		0x3e
#define CODE_PRINTNAME		0x3f
#define CODE_GRAPH2		0x40
#define CODE_GRAPHNAME		0x41
#define CODE_ZOOM		0x42
#define CODE_NSROWS		0x44
#define CODE_NSCOLS		0x45
#define CODE_RULER		0x46
#define CODE_NNAME		0x47
#define CODE_ACOMM		0x48
#define CODE_AMACRO		0x49
#define CODE_PARSE		0x4a
#define CODE_WKSPWORD		0x4b
#define CODE_HIDVEC1		0x64
#define CODE_HIDVEC2		0x65
#define CODE_PARSERANGES	0x66
#define CODE_RRANGES		0x67
#define CODE_MATRIXRANGES	0x69
#define CODE_MYSTERY		0x6b
#define CODE_CPI		0x96
#define CODE_STYLE		0x9d

/* --- the tokens of a Lotus formula (LotusFunctionCodes) --- */
#include "lotus123Functions.h"


#define LOTUS_FORMAT_GENERAL		0xf1	/* 1 | SPECIAL (7<<4) | protection */
#define LOTUS_MAX_STRING_LEN		240

/* --- the cells of a transfer item (ssheet.def, DOS16 layout) --- */

#define CELL_COMMON_SIZE	12
#define CC_TYPE_OFFSET		4
#define CT_TEXT_		0
#define CT_CONSTANT_		2
#define CT_FORMULA_		4
#define CT_EMPTY_		10
#define CELL_CONSTANT_SIZE	(CELL_COMMON_SIZE + 10)
#define CELL_TEXT_SIZE		CELL_COMMON_SIZE
#define CELL_FORMULA_SIZE	25
#define CF_RETURN_OFFSET	12
#define CF_CURRENT_OFFSET	13
#define CF_FORMULASIZE_OFFSET	23
#define MAX_CELL_TEXT_LENGTH_	511
#define CELL_TEXT_BUFFER_SIZE_	(MAX_CELL_TEXT_LENGTH_ + CELL_TEXT_SIZE)
#define CELL_FORMULA_BUFFER_SIZE_ (512 + CELL_FORMULA_SIZE)

#define RT_VALUE_		0
#define RT_TEXT_		1
#define RT_ERROR_		2

/* --- the import (Import directory) --- */

#define IMPORT_FORMULA_MAX_TOKENS	256
#define IMPORT_FORMULA_MAX_NODES	256
#define NULL_NODE			0xffff

/* ImportFunctionTokenType */
#define IMPORT_OPERAND		0
#define IMPORT_UNARY_OP		1
#define IMPORT_BINARY_OP	2
#define IMPORT_PARENTHESES	3
#define IMPORT_FUNCTION		4
#define IMPORT_END_OF_EXPR	5

/* ImportFormulaNode (the asm's, with the offsets into the Lotus data
 * stream of the record kept as indexes) */
typedef struct {
    byte	token;			/* Lotus opcode */
    byte	tokenType;
    byte	numChildren;
    word	tokenOffset;		/* offset into the Lotus data stream */
    word	childOffset;		/* index of the child node */
    word	siblingOffset;		/* index of the sibling node */
} ImportFormulaNode;

/* ImportStackFrame, SSM_local and the formula state of the asm */
typedef struct {
    LotusCache	*cache;
    word	endRow;
    word	endCol;
    SSMetaStruc	ss;
    /* the record being processed */
    byte	*rec;			/* the Lotus record data */
    word	recSize;
    /* the formula: the node array, the node stack, the output */
    const byte	*stream;		/* Lotus data stream of the formula */
    word	streamSize;
    word	streamPos;
    ImportFormulaNode *nodes;
    word	nodeCount;
    word	nodeStack[IMPORT_FORMULA_MAX_TOKENS];
    word	nodeStackTop;
    word	root;
    byte	*out;			/* the GeoCalc formula buffer */
    word	outPos;
} LotusImport;

/* Import/importUtils.c */
extern const byte ImportTable[128];
TransError ImportInputGetWord(LotusImport *f, word *w);
TransError ImportInputBufferLotusRecord(LotusImport *f, word size);
void ImportInputClearLotusRecord(LotusImport *f);
void ImportTranslateText(const byte *src, word srcLen, word maxChars,
			 byte *dest);
void ImportSaveCell(LotusImport *f, word size, const byte *cell);

/* Import/importCell.c */
TransError ImportProcessName(LotusImport *f);
TransError ImportProcessInteger(LotusImport *f);
TransError ImportProcessNumber(LotusImport *f);
TransError ImportProcessLabel(LotusImport *f);
TransError ImportProcessFormula(LotusImport *f);

/* Import/importPostfixToInfix.c */
Boolean ImportStosb(LotusImport *f, byte b);
TransError ImportFormulaLotusPostfixToCalcInfix(LotusImport *f,
						const byte *data, word size);

/* Import/importTraverseTree.c: the traversal of the tree (TRUE: error) */
Boolean ImportFormulaTraverseTree(LotusImport *f, word node);

/* --- the export (Export directory) --- */

#define EXPORT_STACK_FRAME_BUF_SIZE	CELL_FORMULA_BUFFER_SIZE_
#define EXPORT_STACK_FRAME_ENTRY_BUF_SIZE \
	(CELL_FORMULA_BUFFER_SIZE_ + 12)	/* + size SSMetaEntry */
#define OPERATOR_STACK_MAX_ENTRIES	256
#define LOTUS_HEADER_SIZE		1390

/* ExportStackFrame: the file, the transfer item, the scrap, the record
 * that is written (the asm's ESF_token, ESF_length and ESF_data are the
 * record in the order of the file), the entry of the cell and the operator
 * stack of the formulas */
typedef struct {
    FileHandle	file;
    Boolean	writeError;
    SSMetaStruc	ss;
    word	startRow, startCol, endRow, endCol, curRow, curCol;
    word	numRows, numCols;
    byte	entryBuf[EXPORT_STACK_FRAME_ENTRY_BUF_SIZE];
    word	entrySize;			/* the bytes in entryBuf */
    byte	rec[4 + EXPORT_STACK_FRAME_BUF_SIZE];
    byte	opStack[OPERATOR_STACK_MAX_ENTRIES];
    word	opTop;				/* ESF_operatorStackTopOffset */
    byte	opCount;			/* ESF_operatorCount */
} LotusExport;

/* the data of the record being written (ESF_data) */
#define ESF_DATA(f)	((f)->rec + 4)

/* Export/exportHeader.c */
extern const byte LotusFileHeader[LOTUS_HEADER_SIZE];

/* Export/exportUtils.c */
extern const byte ExportTable[128];
void ExportWriteRecord(LotusExport *f, word token, word length);
word ExportTranslateText(const byte *src, word count, byte *dest);

/* Export/exportExport.c: the cell of the entry in f->entryBuf */
void ExportProcessSingleCell(LotusExport *f);

/* Export/exportInfixToPostfix.c: the tokens of the formula (at most
 * size bytes) as Lotus' postfix into ESF_DATA at pos; returns the end
 * (the formula is the error function if it could not be converted) */
word ExportFormulaCalcInfixToLotusPostfix(LotusExport *f,
					  const byte *tokens, word size,
					  word pos);

#endif
