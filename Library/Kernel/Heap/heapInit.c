/*
 * heapInit.c -- the size of the heap for the heap space scheme (after
 * InitHeapSize of heapInit.asm).
 *
 * The asm took the heap between KLV_heapStart and KLV_heapEnd.  Here the
 * heap is the host's memory that GHAL gives GEOS (ghal_mem_get_info);
 * from it, in K, go the reserves of [heapspace] as in the asm:
 * (docReserve + execReserve) * concurrency and sysReserve, and
 * heapAdjustment is added.  Without a known size the scheme is off.
 * [heapspace] heapSpaceLimitsEnforced (default true) turns it on.
 *
 * The rest of heapInit.asm (InitHeap: the DOS memory, the fixed and
 * movable blocks) has no counterpart: the heap is GHAL memory
 * (heapHigh.c).
 */
#include "kernelC.h"
#include "ghal.h"
#include <initfile.h>

#include <string.h>

/* (kernelConstant.def) */
#define DOC_RESERVE_DEFAULT	32	/* K per application, documents */
#define EXEC_RESERVE_DEFAULT	50	/* K per application, execution */
#define CONCURRENCY_DEFAULT	4	/* applications at once */
#define SYS_RESERVE_DEFAULT	209	/* K for the system libraries */

/* (heapVariable.def) */
sdword heapSize;
Boolean heapSpaceLimitsEnforced;

static const char heapSpaceCategoryString[] = "heapspace";

/* an integer of [heapspace], or the default */
static word ReadInteger(const char *key, word def)
{
    word v = def;

    if (InitFileReadInteger(heapSpaceCategoryString, key, &v))
	v = def;
    return v;
}

void InitHeapSize(void)
{
    ghal_mem_info mi;
    uint64_t k;
    sdword size, perApp;
    Boolean enforced = TRUE;

    memset(&mi, 0, sizeof(mi));
    if (ghal_mem_get_info(&mi) != GHAL_OK)
	mi.total = 0;
    k = mi.total / 1024;
    size = k > 0x7fffffff ? 0x7fffffff : (sdword) k;
    /* the space set aside for the applications (may go negative) */
    perApp = (sdword) ReadInteger("docReserve", DOC_RESERVE_DEFAULT) +
	     ReadInteger("execReserve", EXEC_RESERVE_DEFAULT);
    size -= perApp * ReadInteger("concurrency", CONCURRENCY_DEFAULT);
    size += (sword) ReadInteger("heapAdjustment", 0);
    size -= ReadInteger("sysReserve", SYS_RESERVE_DEFAULT);
    if (InitFileReadBoolean(heapSpaceCategoryString,
			    "heapSpaceLimitsEnforced", &enforced))
	enforced = TRUE;
    heapSpaceLimitsEnforced = enforced && mi.total != 0;
    heapSize = size;
}
