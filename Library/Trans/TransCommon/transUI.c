/*
 * transUI.c -- after transUI.asm: TransGetImportUI, TransGetExportUI,
 * TransInitImportUI, TransInitExportUI, TransGetImportOptions and
 * TransGetExportOptions of a translation library without options UI
 * (IMPORT_OPTIONS_EXIST and EXPORT_OPTIONS_EXIST FALSE): no UI, no
 * options.
 *
 * Not ported yet: GetSpecificUI and GetImportSpecificUI (the options
 * UI of a format from the library's FormatStrings, MAP_CONTROL_EXIST),
 * which a library with options needs.
 */
#include "transCommonGlobal.h"

#if !defined(IMPORT_OPTIONS_EXIST) || !defined(EXPORT_OPTIONS_EXIST)
#error "Set IMPORT_OPTIONS_EXIST and EXPORT_OPTIONS_EXIST to 1 or 0."
#endif
#if IMPORT_OPTIONS_EXIST || EXPORT_OPTIONS_EXIST
#error "GetSpecificUI (options UI) has no C port yet."
#endif

/***********************************************************************
 *		TransGetImportUI
 ***********************************************************************
 * SYNOPSIS:	Get the import UI (if any) for the passed format: a
 *		dummy routine used when there are no import options
 * RETURN:	NullOptr (the asm: cx = 0, no import UI); *superclass
 *		NULL (the asm left bx:ax as it was: impex reads it only
 *		with a UI)
 ***********************************************************************/
optr
TransGetImportUI(word formatNumber, ClassStruct **superclass)
{
    (void) formatNumber;
    *superclass = NULL;
    return NullOptr;
}

/***********************************************************************
 *		TransGetImportOptions
 ***********************************************************************
 * SYNOPSIS:	Get the import options (if any) for the passed format:
 *		a dummy routine used when there are no import options
 * RETURN:	0 (no import options)
 ***********************************************************************/
MemHandle
TransGetImportOptions(word formatNumber, MemHandle ui)
{
    (void) formatNumber;
    (void) ui;
    return 0;
}

/***********************************************************************
 *		TransGetExportUI
 ***********************************************************************
 * SYNOPSIS:	Get the export UI (if any) for the passed format: a
 *		dummy routine used when there are no export options
 * RETURN:	NullOptr (no export UI); *superclass NULL
 ***********************************************************************/
optr
TransGetExportUI(word formatNumber, ClassStruct **superclass)
{
    (void) formatNumber;
    *superclass = NULL;
    return NullOptr;
}

/***********************************************************************
 *		TransGetExportOptions
 ***********************************************************************
 * SYNOPSIS:	Get the export options (if any) for the passed format:
 *		a dummy routine used when there are no export options
 * RETURN:	0 (no export options)
 ***********************************************************************/
MemHandle
TransGetExportOptions(word formatNumber, MemHandle ui)
{
    (void) formatNumber;
    (void) ui;
    return 0;
}

/***********************************************************************
 *		TransInitImportUI, TransInitExportUI
 ***********************************************************************
 * SYNOPSIS:	Dummy routines for initializing the import and export
 *		UI (a library with INIT_IMPORT_UI / INIT_EXPORT_UI has
 *		its own)
 ***********************************************************************/
#ifndef INIT_IMPORT_UI
void
TransInitImportUI(optr ui)
{
    (void) ui;
}
#endif

#ifndef INIT_EXPORT_UI
void
TransInitExportUI(optr ui)
{
    (void) ui;
}
#endif
