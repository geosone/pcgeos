/*
 * geodesC.c -- C interfaces of geode routines (geodesC.asm).
 *
 * GeodeResolveOptrAt: Port32 only.  Static data of a geode (a table of
 * optrs, a GenControl feature list) holds unrelocated optrs (GOCR_SOPTR,
 * Port32/ABI.md section 4); another geode that reads them resolves them
 * with the resource handles of the geode whose module holds the data.
 */
#include "kernelC.h"
#include "geodesVariable.h"
#include "geosmod.h"
#include "ghal.h"

optr GeodeResolveOptrAt(const void *where, optr o)
{
    GeodeHandle g;
    optr r = o;

    if (!GOCR_IS_UNRELOCATED(o))
	return o;
    GeodeLock();
    for (g = geodeListPtr; g; g = GeodeCoreOf(g)->GC_next) {
	GeodeCore *c = GeodeCoreOf(g);

	if (c->GC_module && c->GC_info &&
	    ghal_module_contains(c->GC_module, where)) {
	    const GeosModuleInfo *info = c->GC_info;

	    r = GocrResolveWith(o, info->GM_resourceHandles);
	    break;
	}
    }
    GeodeUnlock();
    return r;
}
