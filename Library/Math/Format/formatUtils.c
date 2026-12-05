/*
 * formatUtils.c -- after formatUtils.asm: a free entry of a format array
 * in a memory block (the older format array of Format/, which no part
 * of the library or its manager includes; see formatMain.c).
 */
#include <geos.h>
#include <heap.h>
#include <math.h>
#include <ec.h>
#include "../mathGlobals.h"
#include "../mathConstants.h"
#include "formatInt.h"

#define FORMAT_ENTRY(base, off) ((FormatEntry *)((byte *)(base) + (off)))

/* FloatFormatUseFreeFormatEntry: a free entry of the locked format
 * array, marked used (the block grows by one if none is); NULL if it
 * could not grow.  *array follows the block when it moves. */
FormatEntry *FloatFormatUseFreeFormatEntry(MemHandle mem,
                                           FormatArrayHeader **array)
{
    FormatArrayHeader *a = *array;
    word di, end = a->FAH_formatArrayEnd;

    for (di = sizeof(FormatArrayHeader); di < end; di += sizeof(FormatEntry))
        if (FORMAT_ENTRY(a, di)->FE_used == 0)
            goto done;
    di = (word)(end + sizeof(FormatEntry));
    if (!MemReAlloc(mem, di, HAF_LOCK | HAF_ZERO_INIT))
        return NULL;
    a = *array = MemDeref(mem);
    a->FAH_formatArrayEnd = di;
    a->FAH_numFormatEntries++;
    di = (word)(di - sizeof(FormatEntry));
    FORMAT_ENTRY(a, di)->FE_sig = FORMAT_ENTRY_SIG;
done:
    FORMAT_ENTRY(a, di)->FE_used = 0xff;
    return FORMAT_ENTRY(a, di);
}
