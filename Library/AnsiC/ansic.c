/*
 * ansic.c -- after ansic.asm: the library's entry routine (AnsiCEntry),
 * which reserves the private data words of every geode for malloc and
 * the streams, and the routines that keep a handle in them.
 *
 * Port32: six words instead of three, a 32-bit handle taking two (ansic.h).
 */
#include <geos.h>
#include <geode.h>
#include <library.h>
#include "ansic.h"

word mallocOffset;
word streamOffset;

Handle AnsiCPrivReadHandle(GeodeHandle gh, word offset)
{
    word w[2];

    GeodePrivRead(gh, (word) (mallocOffset + offset), 2, w);
    return (Handle) w[0] | ((Handle) w[1] << 16);
}

Boolean AnsiCPrivWriteHandle(GeodeHandle gh, word offset, Handle h)
{
    word w[2];

    w[0] = (word) h;
    w[1] = (word) (h >> 16);
    return GeodePrivWrite(gh, (word) (mallocOffset + offset), 2, w);
}

/* FALSE if all is well (the asm: carry clear) */
Boolean _pascal AnsiCEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_DETACH) {
	GeodePrivFree(mallocOffset, ANSIC_PRIV_WORDS);
	return FALSE;
    }
    if (ty != LCT_ATTACH)
	return FALSE;
    mallocOffset = GeodePrivAlloc(GeodeGetCodeProcessHandle(),
				  ANSIC_PRIV_WORDS);
    if (!mallocOffset)
	return TRUE;		/* no private data */
    streamOffset = (word) (mallocOffset + 8);
    return FALSE;
}
