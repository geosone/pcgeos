/*
 * cellMain.c -- after cellMain.asm: the library's entry routine, which
 * has nothing to do.
 */
#include <geos.h>
#include <library.h>

/* FALSE: all is well (the asm: carry clear) */
Boolean _pascal CellEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) ty;
    (void) client;
    return FALSE;
}
