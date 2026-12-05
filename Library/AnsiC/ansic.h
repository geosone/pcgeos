/*
 * ansic.h -- after ansic.def: what the parts of the ANSI C library share.
 *
 * Port32: each geode's private data (GeodePrivAlloc) holds three handles
 * for the library, two words each (handles are 32 bits): the list of
 * small malloc heaps, the list of large malloc blocks and the head of
 * the geode's stream list.  The asm kept three words.
 */
#ifndef ANSIC_H
#define ANSIC_H

#include <geos.h>

#define EOF	(-1)

/* words of private data per geode, and where each handle is in them */
#define ANSIC_PRIV_WORDS	6
#define MALLOC_SMALL_LIST	0	/* bytes from mallocOffset */
#define MALLOC_LARGE_LIST	4

extern word mallocOffset;	/* GeodePrivAlloc offset of the 6 words */
extern word streamOffset;	/* mallocOffset + 8 */

/* a handle kept in two words of a geode's private data */
extern Handle AnsiCPrivReadHandle(GeodeHandle gh, word offset);
extern Boolean AnsiCPrivWriteHandle(GeodeHandle gh, word offset, Handle h);

#endif
