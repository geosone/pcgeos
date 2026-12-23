/*
 * export.c -- after export.asm: the export of a spreadsheet transfer item
 * to a Lotus 1-2-3 file (TransExport): the header of the file
 * (ExportWriteHeader: the template of exportHeader.c with the range of the
 * cells), the names (ExportWriteNameData), the cells (ExportWriteCellData:
 * the entries of the cell data array in the order of the rows, each into
 * the record of its type, exportExport.c) and the end of file record
 * (ExportClose).  The export has one format version for both formats: the
 * file of 1-2-3 2.0 (BOF 0x0406).
 *
 * Kept as the asm has it: a record of a name (CODE_NAME, 24 bytes) is
 * written for each name of the item, with no data (ExportTranslateName,
 * which would have made the range of the name, is `if 0' in the asm).
 * What the port decides: the write of the file is checked (the asm did
 * not look at the error of FileWrite), a failed write is TE_FILE_WRITE.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "lotus123Constant.h"
#include "transCommonGlobal.h"

/* ExportWriteHeader: the template with the range of the cells, which is
 * the data of the second record (the BOF record is 6 bytes, the header of
 * the range record 4) */
static void
ExportWriteHeader(LotusExport *f)
{
    byte *h = malloc(LOTUS_HEADER_SIZE);
    word *r[4] = { &f->startCol, &f->startRow, &f->endCol, &f->endRow };
    word i;

    if (!h) {
	f->writeError = TRUE;
	return;
    }
    memcpy(h, LotusFileHeader, LOTUS_HEADER_SIZE);
    for (i = 0; i < 4; i++) {
	h[10 + 2 * i] = (byte) *r[i];
	h[10 + 2 * i + 1] = (byte) (*r[i] >> 8);
    }
    if (FileWrite(f->file, h, LOTUS_HEADER_SIZE, FALSE) != LOTUS_HEADER_SIZE)
	f->writeError = TRUE;
    free(h);
}

/* ExportRetrieveEntry: the entry into entryBuf (cut at its size) */
static void
ExportRetrieveEntry(LotusExport *f, const SSMetaEntry *e)
{
    word size = (word) (sizeof(SSMetaEntry) + e->SSME_entryDataSize);

    if (size > EXPORT_STACK_FRAME_ENTRY_BUF_SIZE)
	size = EXPORT_STACK_FRAME_ENTRY_BUF_SIZE;
    memset(f->entryBuf, 0, sizeof(f->entryBuf));
    memcpy(f->entryBuf, e, size);
    f->entrySize = size;
}

/* ExportUnlockSSMetaDataArrayIfEntriesPresent */
static void
ExportUnlockData(LotusExport *f)
{
    if (SSMetaDataArrayGetNumEntries(&f->ss))
	SSMetaDataArrayUnlock(&f->ss);
}

/* ExportWriteNameData: a record without data for every name */
static void
ExportWriteNameData(LotusExport *f)
{
    const SSMetaEntry *e;

    f->ss.SSMDAS_dataArraySpecifier = DAS_NAME;
    SSMetaDataArrayResetEntryPointer(&f->ss);
    while ((e = SSMetaDataArrayGetNextEntry(&f->ss)) != NULL) {
	ExportRetrieveEntry(f, e);
	memset(ESF_DATA(f), 0, 24);
	ExportWriteRecord(f, CODE_NAME, 24);
    }
    ExportUnlockData(f);
}

/* ExportWriteCellData: the record of every cell */
static void
ExportWriteCellData(LotusExport *f)
{
    const SSMetaEntry *e;

    f->ss.SSMDAS_dataArraySpecifier = DAS_CELL;
    SSMetaDataArrayResetEntryPointer(&f->ss);
    while ((e = SSMetaDataArrayGetNextEntry(&f->ss)) != NULL) {
	ExportRetrieveEntry(f, e);
	f->curRow = e->SSME_coordRow;
	f->curCol = e->SSME_coordCol;
	ExportProcessSingleCell(f);
    }
    ExportUnlockData(f);
}

/***********************************************************************
 *		TransExport
 ***********************************************************************
 * SYNOPSIS:	Export a spreadsheet transfer item to a Lotus file: the
 *		range of the file is the scrap (the rows and columns of
 *		the item)
 * RETURN:	the TransError
 ***********************************************************************/
TransError
TransExport(ExportFrame *frame, MemHandle *customMsg)
{
    LotusExport *f;
    TransError err;

    *customMsg = 0;
    if (frame->EF_clipboardFormat != CIF_SPREADSHEET ||
	frame->EF_manufacturerID != MANUFACTURER_ID_GEOWORKS)
	return TE_EXPORT_INVALID_CLIPBOARD_FORMAT;
    if (!frame->EF_transferVMChain)
	return TE_EXPORT_FILE_EMPTY;
    f = calloc(1, sizeof(LotusExport));
    if (!f)
	return TE_OUT_OF_MEMORY;
    f->file = frame->EF_outputFile;
    SSMetaInitForRetrieval(&f->ss, frame->EF_transferVMFile,
			   VMCHAIN_GET_VM_BLOCK(frame->EF_transferVMChain));
    /* ExportInit */
    FloatInit(FP_DEFAULT_STACK_SIZE, FLOAT_STACK_GROW);
    f->numRows = f->ss.SSMDAS_scrapRows;
    f->numCols = f->ss.SSMDAS_scrapCols;
    f->startRow = f->startCol = f->endRow = f->endCol = 0;
    if ((sword) (f->numRows - 1) >= 0)
	f->endRow = (word) (f->numRows - 1);
    if ((sword) (f->numCols - 1) >= 0)
	f->endCol = (word) (f->numCols - 1);
    ExportWriteHeader(f);
    ExportWriteNameData(f);
    ExportWriteCellData(f);
    /* ExportClose */
    ExportWriteRecord(f, CODE_EOF, 0);
    FileCommit(f->file, FALSE);
    FloatExit();
    err = f->writeError ? TE_FILE_WRITE : TE_NO_ERROR;
    free(f);
    return err;
}
