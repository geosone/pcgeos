/*
 * transUI.c -- after transUI.asm: TransGetImportUI, TransGetExportUI,
 * TransInitImportUI, TransInitExportUI, TransGetImportOptions and
 * TransGetExportOptions of a translation library without options UI
 * (IMPORT_OPTIONS_EXIST and EXPORT_OPTIONS_EXIST FALSE): no UI, no
 * options.
 *
 * A library with options UI supplies those routines of its own.
 */
#include "transCommonGlobal.h"

#if !defined(IMPORT_OPTIONS_EXIST) || !defined(EXPORT_OPTIONS_EXIST)
#error "Set IMPORT_OPTIONS_EXIST and EXPORT_OPTIONS_EXIST to 1 or 0."
#endif
#if IMPORT_OPTIONS_EXIST || EXPORT_OPTIONS_EXIST
/* A library with options UI has its own TransGetImportUI and
 * TransGetExportUI (they return the optr of its UI resource, which
 * the asm took from the format table) and its own TransGet...Options,
 * which read the choices of the duplicated UI. */
#endif

#if !IMPORT_OPTIONS_EXIST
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

#endif /* !IMPORT_OPTIONS_EXIST */

#if !EXPORT_OPTIONS_EXIST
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

#endif /* !EXPORT_OPTIONS_EXIST */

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
