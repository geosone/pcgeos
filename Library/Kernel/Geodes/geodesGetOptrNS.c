/*
 * geodesGetOptrNS.c -- GeodeGetOptrNS of geodesC.asm (Port32).
 *
 * Kept apart from geodesC.c: Port32/Tests/Goc/test_gocres.c defines its own
 * GeodeResolveOptrAt, and an object holding both would collide with it when
 * the kernel's export table pulls this function in.
 *
 * The optr of an object of the calling geode: a relocated optr is returned
 * as it is, an unrelocated one (GOCR_SOPTR from static data) is resolved
 * with the resource handles of the geode the calling thread belongs to.
 */
#include "kernelC.h"
#include "geodesVariable.h"
#include "geosmod.h"
#include "ghal.h"

optr GeodeGetOptrNS(optr obj)
{
    GeodeHandle g;
    optr r = obj;

    if (!GOCR_IS_UNRELOCATED(obj))
	return obj;
    GeodeLock();
    g = GeodeGetProcessHandle();
    if (g && GeodeCoreOf(g)->GC_info)
	r = GocrResolveWith(obj, ((const GeosModuleInfo *)
				  GeodeCoreOf(g)->GC_info)->GM_resourceHandles);
    GeodeUnlock();
    return r;
}
