/*
 * transCommonGlobal.h -- after transCommonGlobal.def: what every
 * translation library has of TransCommon (Port32, C).
 *
 * A library's build sets what its manager file set before including
 * transLibEntry.asm and transUI.asm (TRUE 1, FALSE 0):
 *   REENTRANT_CODE		the library uses no global variables (no
 *				semaphore around it)
 *   IMPORT_OPTIONS_EXIST	the formats have import options UI
 *   EXPORT_OPTIONS_EXIST	the formats have export options UI
 * The TransRoutine entries themselves (TransGetImportUI ...) have the
 * types of xlatLib.h's Port32 section.
 */
#ifndef __TRANSCOMMONGLOBAL_H
#define __TRANSCOMMONGLOBAL_H

#include <geos.h>
#include <library.h>
#include <object.h>
#include <xlatLib.h>

/* transLibEntry.c (ResidentCode) */
Boolean TransLibraryEntry(LibraryCallType ty, GeodeHandle client);
void TransLibraryThreadPSem(void);
void TransLibraryThreadVSem(void);

/* transUI.c (TransCommonCode): the TransRoutine entries 0 to 5 */
optr TransGetImportUI(word formatNumber, ClassStruct **superclass);
optr TransGetExportUI(word formatNumber, ClassStruct **superclass);
void TransInitImportUI(optr ui);
void TransInitExportUI(optr ui);
MemHandle TransGetImportOptions(word formatNumber, MemHandle ui);
MemHandle TransGetExportOptions(word formatNumber, MemHandle ui);

/* the library's own: TR_IMPORT, TR_EXPORT, TR_GET_FORMAT */
TransError TransImport(ImportFrame *frame, TransImportResult *result);
TransError TransExport(ExportFrame *frame, MemHandle *customMsg);
TransError TransGetFormat(FileHandle file, word *formatNumber);

#endif /* __TRANSCOMMONGLOBAL_H */
