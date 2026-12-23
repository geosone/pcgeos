/*
 * ssmetaInt.h -- what the files of the ssmeta library share (the asm's
 * ssmetaConstant.def and its near routines).  Included by the .goc files
 * after <stdapp.goh> (the clipboard's types).
 *
 * Port32: the asm passed the SSMetaStruc in dx:bp (es:bp inside) and
 * returned entries in ds:si, cx, with the carry for "none"; here the
 * struc is a pointer, an entry a pointer and a size, and the internal
 * routines return TRUE where the asm set the carry.
 */
#ifndef SSMETA_INT_H
#define SSMETA_INT_H

#include <geos.h>
#include <heap.h>
#include <vm.h>
#include <hugearr.h>
#include <ec.h>
#include <ssmeta.h>

/* the fatal errors (ssmetaConstant.def, enum FatalErrors from 0) */
enum {
    SSMETA_ASSERTION_FAILED,
    SSMETA_BAD_DATA_ARRAY_RECORD,
    SSMETA_BAD_ENTRY,
    SSMETA_BAD_FLAGS,
    SSMETA_INVALID_RESULT,
    SSMETA_BAD_SSMETA_STRUC,
    SSMETA_BAD_CELL_TYPE,
    SSMETA_CLIPNAME_TOO_LONG
};

#define SSMETA_STRUC_SIG		0x7763
#define SSMETA_DATA_ARRAY_RECORD_SIG	0x3107
#define SSMETA_DATA_ENTRY_SIG		0x6307

/* SSMetaBinSearchConditionType */
#define CHECK_INDEX_TOO_SMALL	0
#define CHECK_INDEX_TOO_LARGE	1
#define CHECK_INDEX_EQUAL	2

#define SSMETA_NUM_SPECIFIERS	5

/*
 * The cell data of a DAS_CELL entry, the attributes of a DAS_STYLE one
 * and a DAS_FIELD one's FieldInfoBlock (ssheet.def, ffile.def): DOS16
 * byte offsets, the data is the spreadsheet's (Port32/ABI.md 13bk).
 */
#define SSM_CC_TYPE		4	/* CellCommon: CC_type (byte) */
#define SSM_CC_ATTRS		6	/* CC_attrs (word) */
#define SSM_CELL_COMMON_SIZE	12	/* CT_text, CC_current */
#define SSM_CF_RETURN		12	/* CellFormula: CF_return (byte) */
#define SSM_CF_CURRENT		13	/* CF_current (ReturnValue) */
#define SSM_CF_FORMULA_SIZE	23	/* CF_formulaSize (word) */
#define SSM_CF_FORMULA		25	/* CF_formula */
#define SSM_CA_FORMAT		25	/* CellAttrs: CA_format (word) */
#define SSM_FIB_FIELD_NAME	1	/* FieldInfoBlock: FIB_fieldName */

/* CellType, ReturnType */
#define SSM_CT_TEXT		0
#define SSM_CT_CONSTANT		2
#define SSM_CT_FORMULA		4
#define SSM_CT_LAST		14	/* CellType: 7 types, step 2 */
#define SSM_RT_VALUE		0
#define SSM_RT_TEXT		1

/* a little-endian word of DOS16 data */
#define SSM_GET_WORD(p)	((word) (((const byte *) (p))[0] | \
				 (((const byte *) (p))[1] << 8)))

/* ssmetaInitAndExitCode.goc */
void SSMetaInitStruc(SSMetaStruc *ssm);
void SSMetaInitHeaderBlock(SSMetaStruc *ssm);

/* ssmetaMain.goc */
Boolean SSMetaGetNextEntryLow(SSMetaStruc *ssm, SSMetaEntry **entry,
			      word *size);
Boolean SSMetaGetEntryByTokenLow(SSMetaStruc *ssm, word token,
				 SSMetaEntry **entry, word *size);
Boolean SSMetaGetEntryByCoordLow(SSMetaStruc *ssm, SSMetaEntry **entry,
				 word *size);
Boolean SSMetaGetNthEntryLow(SSMetaStruc *ssm, word n, SSMetaEntry **entry,
			     word *size);
Boolean SSMetaLocateOrAddEntryLow(SSMetaStruc *ssm, word token,
				  word entryDataSize, const void *entryData);
SSMetaEntryDescriptor *SSMetaGetEntryDescriptor(SSMetaStruc *ssm);

/* ssmetaDataRecord.goc */
Boolean SSMetaFieldNameLockLow(SSMetaStruc *ssm, char **text, word *size,
			       MemHandle *mh);
Boolean SSMetaDataRecordFieldLockLow(SSMetaStruc *ssm, char **text,
				     word *size, MemHandle *mh);
Boolean SSMetaFormatCellTextLow(SSMetaStruc *ssm, SSMetaEntry *entry,
				word entrySize, char **text, word *size,
				MemHandle *mh);

/* ssmetaUtils.goc */
SSMetaDataArrayRecord *SSMetaGetDataArrayRecord(SSMetaStruc *ssm,
						MemHandle *mh);
SSMetaHeaderBlock *SSMetaLockHeaderBlk(SSMetaStruc *ssm, MemHandle *mh);
Boolean SSMetaLockDataArrayEntry(SSMetaStruc *ssm, dword n,
				 SSMetaEntry **entry, word *size);
VMBlockHandle SSMetaLinkBlock(SSMetaHeaderBlock *hdr,
			      SSMetaDataArrayRecord *rec);

/* the error checks (ssmetaMain.goc) */
#if ERROR_CHECK
void ECCheckSSMetaStruc(const SSMetaStruc *ssm);
void ECCheckDataArrayRecord(const SSMetaDataArrayRecord *rec);
void ECCheckSSMetaEntry(const SSMetaEntry *entry);
#else
#define ECCheckSSMetaStruc(s)		((void) 0)
#define ECCheckDataArrayRecord(r)	((void) 0)
#define ECCheckSSMetaEntry(e)		((void) 0)
#endif

#endif
