/*
 * transLibEntry.c -- after transLibEntry.asm: the entry point of a
 * translation library whose code is reentrant (REENTRANT_CODE TRUE),
 * and the dummy semaphore routines around it.
 *
 * A library with global variables (REENTRANT_CODE FALSE) takes
 * transSemaphore.asm instead, which has no C port yet.
 */
#include "transCommonGlobal.h"

#ifndef REENTRANT_CODE
#error "Set REENTRANT_CODE to 1 or 0 for the translation library."
#endif
#if !REENTRANT_CODE
#error "transSemaphore.asm (REENTRANT_CODE FALSE) has no C port yet."
#endif

/***********************************************************************
 *		TransLibraryEntry
 ***********************************************************************
 * SYNOPSIS:	Entry/initialization point for translation library
 *		(the kernel calls it upon loading the library): nothing
 *		to do
 * RETURN:	FALSE (the asm: carry clear, init went ok)
 ***********************************************************************/
Boolean
TransLibraryEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) ty;
    (void) client;
    return FALSE;
}

/***********************************************************************
 *		TransLibraryThreadPSem, TransLibraryThreadVSem
 ***********************************************************************
 * SYNOPSIS:	Dummy routines for translation libraries without
 *		semaphore
 ***********************************************************************/
void
TransLibraryThreadPSem(void)
{
}

void
TransLibraryThreadVSem(void)
{
}
