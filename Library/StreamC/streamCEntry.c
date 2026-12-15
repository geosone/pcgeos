/*
 * streamCEntry.c -- after streamCEntry.asm: the library entry.  The asm
 * allocated the semaphore of the callback list at attach and freed it at
 * detach; the list is gone on Port32 (the driver calls the notification
 * routine itself), so there is nothing to do.
 */
#include "streamCInt.h"

Boolean
StreamCEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) ty;
    (void) client;
    return FALSE;
}
