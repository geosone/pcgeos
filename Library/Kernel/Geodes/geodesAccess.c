/*
 * geodesAccess.c -- information about geodes (after geodesAccess.asm).
 */
#include "kernelC.h"
#include "geodesMacro.h"
#include "geosmod.h"

#include <string.h>

/* the geode of the running thread */
GeodeHandle GeodeGetProcessHandle(void)
{
    return HandleEntryOf(KernelThisThread())->HE_owner;
}

static GeodeCore *CoreOrCurrent(GeodeHandle *gh)
{
    GeodeCore *c;

    if (!*gh)
	*gh = GeodeGetProcessHandle();
    c = GeodeCoreOf(*gh);
    if (!c)
	KernelFatal(GEODE_NOT_LOADED);
    return c;
}

/*
 * GGIT_ATTRIBUTES and GGIT_GEODE_REF_COUNT return the value; the others
 * fill buf and return 0.  A module has no release number (zeros) and
 * no type apart from its attributes (GGIT_TYPE returns 0).
 */
word GeodeGetInfo(GeodeHandle gh, GeodeGetInfoType info, void *buf)
{
    GeodeCore *c;
    word r = 0;

    GeodeLock();
    c = CoreOrCurrent(&gh);
    switch (info) {
    case GGIT_ATTRIBUTES:
	r = c->GC_attrs;
	break;
    case GGIT_GEODE_RELEASE:
	memcpy(buf, &INFO(c)->GM_release, sizeof(ReleaseNumber));
	break;
    case GGIT_GEODE_PROTOCOL: {
	ProtocolNumber p;
	p.PN_major = INFO(c)->GM_protoMajor;
	p.PN_minor = INFO(c)->GM_protoMinor;
	memcpy(buf, &p, sizeof(p));
	break;
    }
    case GGIT_TOKEN_ID:
	memcpy(buf, &INFO(c)->GM_token, sizeof(GeodeToken));
	break;
    case GGIT_PERM_NAME_AND_EXT:
	memcpy(buf, c->GC_name, GEODE_NAME_SIZE + GEODE_NAME_EXT_SIZE);
	break;
    case GGIT_PERM_NAME_ONLY:
	memcpy(buf, c->GC_name, GEODE_NAME_SIZE);
	break;
    case GGIT_GEODE_REF_COUNT:
	r = c->GC_refCount;
	break;
    default:
	break;
    }
    GeodeUnlock();
    return r;
}

/* GeodeGetGeodeResourceHandle: the handle of a resource of a geode (0:
 * the running one); GOCR_PROCESS_RES is the geode itself.  EC: the
 * resource must exist (ILLEGAL_RESOURCE). */
MemHandle _pascal GeodeGetGeodeResourceHandle(GeodeHandle geode,
					      word resourceID)
{
    if (!geode)
	geode = GeodeGetProcessHandle();
#if ERROR_CHECK
    if (resourceID != GOCR_PROCESS_RES &&
	resourceID >= GeodeResourceCount(geode))
	KernelFatal(ILLEGAL_RESOURCE);
#endif
    return (MemHandle) GeodeResourceHandle(geode, resourceID);
}

/* the application object ("appobj"), relocated; 0 if there is none */
optr GeodeGetAppObject(GeodeHandle gh)
{
    GeodeCore *c;
    optr o;

    GeodeLock();
    c = CoreOrCurrent(&gh);
    o = INFO(c)->GM_appObj ?
	GocrResolveWith(INFO(c)->GM_appObj, INFO(c)->GM_resourceHandles) : 0;
    GeodeUnlock();
    return o;
}

/* the word the UI keeps for a process (PH_uiData); 0: the running one */
word GeodeGetUIData(GeodeHandle gh)
{
    return CoreOrCurrent(&gh)->GC_uiData;
}

void GeodeSetUIData(GeodeHandle gh, word data)
{
    CoreOrCurrent(&gh)->GC_uiData = data;
}

/* the UI thread of a process (PH_uiThread); 0: none (0: the running
 * process) */
ThreadHandle GeodeGetUIThread(GeodeHandle gh)
{
    return CoreOrCurrent(&gh)->GC_uiThread;
}

DriverInfoStruct *GeodeInfoDriver(GeodeHandle gh)
{
    return GeodeDriverTable(gh);
}
