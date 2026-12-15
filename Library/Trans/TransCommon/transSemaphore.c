/*
 * transSemaphore.c -- after transSemaphore.asm: the entry point of a
 * translation library whose code uses global variables
 * (REENTRANT_CODE FALSE), and the routines that P and V the semaphore
 * around its use: the library makes the semaphore when it is loaded and
 * frees it when it is unloaded.
 */
#include "transCommonGlobal.h"
#include <sem.h>
#include <thread.h>

#ifndef REENTRANT_CODE
#error "Set REENTRANT_CODE to 1 or 0 for the translation library."
#endif
#if REENTRANT_CODE
#error "A reentrant library takes transLibEntry.c."
#endif

static SemaphoreHandle threadSem;

/***********************************************************************
 *		TransLibraryEntry
 ***********************************************************************
 * SYNOPSIS:	Entry/initialization point for translation library (the
 *		kernel calls it upon loading the library): allocate the
 *		semaphore when loaded, free it when unloaded
 * RETURN:	FALSE (init went ok)
 ***********************************************************************/
Boolean
TransLibraryEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_ATTACH)
	threadSem = ThreadAllocSem(1);
    else if (ty == LCT_DETACH && threadSem) {
	ThreadFreeSem(threadSem);
	threadSem = 0;
    }
    return FALSE;
}

/***********************************************************************
 *		TransLibraryThreadPSem, TransLibraryThreadVSem
 ***********************************************************************
 * SYNOPSIS:	P and V the semaphore around the use of the library
 ***********************************************************************/
void
TransLibraryThreadPSem(void)
{
    ThreadPSem(threadSem);
}

void
TransLibraryThreadVSem(void)
{
    ThreadVSem(threadSem);
}
