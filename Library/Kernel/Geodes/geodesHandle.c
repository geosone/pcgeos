/*
 * geodesHandle.c -- after geodesHandle.asm: GeodeFind, GeodeForEach.
 */
#include "kernelC.h"
#include "geodesVariable.h"
#include "geosmod.h"
#include <string.h>

GeodeHandle GeodeFind(const char *name, word numChars, GeodeAttrs attrMatch,
		      GeodeAttrs attrNoMatch)
{
    GeodeHandle gh;

    GeodeLock();
    gh = GeodeFindLow(name, numChars, attrMatch, attrNoMatch);
    /* one that is being freed (its library exit runs) is gone for the
     * caller; the others of that name are not looked for */
    if (gh && GeodeCoreOf(gh)->GC_freeing)
	gh = 0;
    GeodeUnlock();
    return gh;
}

/* GeodeForEach: the loaded geodes from `start' (0: the whole list) to
 * the callback with `data', under the geode lock (which the callback
 * may take again), until the callback returns TRUE; that geode is
 * returned, else 0.  Port32: the asm's registers ax, cx, dx and bp are
 * the callback's `data'; the core block is the callback's to look into
 * with GeodeGetInfo.  The next geode is read before the call, as the
 * asm, so the callback may free the one it is given. */
GeodeHandle GeodeForEach(GeodeHandle start, GeodeForEachCallback *callback,
			 void *data)
{
    GeodeHandle gh, next;

    GeodeLock();
    for (gh = start ? start : geodeListPtr; gh; gh = next) {
	next = ((GeodeCore *) MemDeref(gh))->GC_next;
	if (callback(gh, data))
	    break;
    }
    GeodeUnlock();
    return gh;
}
