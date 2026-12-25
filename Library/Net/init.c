/*
 * init.c -- after init.asm: the library's entry, the net drivers and
 * their domains.
 *
 * On LCT_ATTACH the library reads the init file's category "Net
 * library": "DomainName" (the default domain) and "InitDrivers" (the
 * drivers of SYSTEM/NET to load).  A driver registers its domain with
 * NetRegisterDomain.
 *
 * The asm kept the domains and the drivers in two chunk arrays of an lmem
 * block.  The tables are blocks of the global heap here, grown by
 * MemReAlloc (the lists are short), under a semaphore.
 */
#include "netInt.h"
#include "netDomain.h"
#include <initfile.h>
#include <file.h>
#include <geode.h>
#include <library.h>
#include <sem.h>
#include <Ansi/string.h>

typedef struct {
    DriverStrategy	*DS_strategy;
    GeodeHandle		DS_driverHandle;
    char		DS_domainName[NL_MAX_DOMAIN_NAME_LENGTH + 1];
} DomainStruct;

static const char initCategory[] = "Net library";
static const char initKeyDrivers[] = "InitDrivers";
static const char initKeyDomain[] = "DomainName";
static const char netDriverDirectory[] = "net";

static SemaphoreHandle listSem;		/* the tables */
static MemHandle domainBlock;		/* DomainStruct[domainCount] */
static word domainCount;
static MemHandle driverBlock;		/* GeodeHandle[driverCount] */
static word driverCount;
static char defaultDomainName[NL_MAX_DOMAIN_NAME_LENGTH + 1];
static Boolean attached;

/* the strategy of the default domain, or NULL */
DriverStrategy *NetFindDefaultStrategy(void)
{
    DriverStrategy *strategy = NULL;
    char name[NL_MAX_DOMAIN_NAME_LENGTH + 1];
    DomainStruct *d;
    word i;

    GetDomainFromDomainString(defaultDomainName, name);
    ThreadPSem(listSem);
    if (domainBlock) {
	d = MemLock(domainBlock);
	for (i = 0; i < domainCount; i++)
	    if (!strcmp(d[i].DS_domainName, name)) {
		strategy = d[i].DS_strategy;
		break;
	    }
	MemUnlock(domainBlock);
    }
    ThreadVSem(listSem);
    return strategy;
}

/*
 * AppendBlock: one more element of `size' bytes at the end of the table
 * (*block, *count); the new element, locked (NULL: out of memory).
 */
static void *AppendBlock(MemHandle *block, word *count, word size)
{
    byte *p;

    if (!*block) {
	*block = MemAllocSetOwner(GeodeGetCodeProcessHandle(), size,
				 HF_SWAPABLE | HF_SHARABLE,
			  HAF_STANDARD_NO_ERR | HAF_ZERO_INIT);
	if (!*block)
	    return NULL;
    } else if (!MemReAlloc(*block, (word) ((*count + 1) * size),
			   HAF_NO_ERR | HAF_ZERO_INIT)) {
	return NULL;
    }
    p = MemLock(*block);
    return p + (*count)++ * size;
}

/*
 * NetRegisterDomain: a driver registers its domain name and strategy
 * routine.  Carry set (TRUE): out of memory.
 */
Boolean _pascal NetRegisterDomain(const char *domain, DriverStrategy *strategy,
				  GeodeHandle driver)
{
    char name[NL_MAX_DOMAIN_NAME_LENGTH + 1];
    DomainStruct *d;

    GetDomainFromDomainString(domain, name);
    ThreadPSem(listSem);
    d = AppendBlock(&domainBlock, &domainCount, sizeof(DomainStruct));
    if (!d) {
	ThreadVSem(listSem);
	return TRUE;
    }
    d->DS_strategy = strategy;
    d->DS_driverHandle = driver;
    strcpy(d->DS_domainName, name);
    MemUnlock(domainBlock);
    ThreadVSem(listSem);
    return FALSE;
}

/*
 * NetUnregisterDomain: carry set (TRUE): there is no such domain.
 */
Boolean _pascal NetUnregisterDomain(const char *domain)
{
    char name[NL_MAX_DOMAIN_NAME_LENGTH + 1];
    DomainStruct *d;
    word i;
    Boolean found = FALSE;

    GetDomainFromDomainString(domain, name);
    ThreadPSem(listSem);
    if (domainBlock) {
	d = MemLock(domainBlock);
	for (i = 0; i < domainCount; i++)
	    if (!strcmp(d[i].DS_domainName, name)) {
		memmove(&d[i], &d[i + 1],
			(domainCount - i - 1) * sizeof(DomainStruct));
		domainCount--;
		found = TRUE;
		break;
	    }
	MemUnlock(domainBlock);
    }
    ThreadVSem(listSem);
    return !found;
}

/*
 * NetInitDriverLaunch: load the net driver of the given name from
 * SYSTEM/NET.  The driver imports this library; the reference that gives
 * the library is removed, or the library could never be freed
 * (NukeDriverCallback gives it back before it frees the driver).
 */
static Boolean NetInitDriverLaunch(const char *name, word sectionNum,
				   void *enumData)
{
    GeodeLoadError err;
    GeodeHandle drv;
    GeodeHandle *p;

    (void) sectionNum;
    ++*(word *) enumData;
    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    if (FileSetCurrentPath(0, netDriverDirectory)) {
	drv = GeodeUseDriver(name, 0, 0, &err);
	if (drv) {
	    ThreadPSem(listSem);
	    p = AppendBlock(&driverBlock, &driverCount, sizeof(GeodeHandle));
	    if (p) {
		*p = drv;
		MemUnlock(driverBlock);
	    }
	    ThreadVSem(listSem);
	    (void) GeodeRemoveReference(GeodeGetCodeProcessHandle());
	} else {
	    EC_WARNING(COULD_NOT_LOAD_NET_DRIVER);
	}
    } else {
	EC_WARNING(COULD_NOT_LOAD_NET_DRIVER);
    }
    FilePopDir();
    return FALSE;			/* go on with the next driver */
}

/* the drivers go: each is freed, after the library's reference back */
static void NetFreeDrivers(void)
{
    GeodeHandle *p, drv;
    word n;

    for (;;) {
	ThreadPSem(listSem);
	n = driverCount;
	if (!n) {
	    ThreadVSem(listSem);
	    break;
	}
	p = MemLock(driverBlock);
	drv = p[--driverCount];
	MemUnlock(driverBlock);
	ThreadVSem(listSem);
	GeodeAddReference(GeodeGetCodeProcessHandle());
	(void) GeodeFreeDriver(drv);
    }
}

/*
 * NetLibraryEntry: LCT_ATTACH reads the init file's domain and loads
 * the drivers; LCT_DETACH frees the drivers.
 */
Boolean _pascal NetLibraryEntry(LibraryCallType ty, GeodeHandle client)
{
    word size;
    word driversSeen;

    (void) client;
    if (ty == LCT_DETACH) {
	NetFreeDrivers();
	if (domainBlock) {
	    MemFree(domainBlock);
	    domainBlock = 0;
	    domainCount = 0;
	}
	if (driverBlock) {
	    MemFree(driverBlock);
	    driverBlock = 0;
	}
	ThreadFreeSem(netDriverSem);
	ThreadFreeSem(listSem);
	netDriverSem = listSem = 0;
	attached = FALSE;
	return FALSE;
    }
    if (ty != LCT_ATTACH)
	return FALSE;
    EC_ERROR_IF(attached, NET_LIBRARY_ATTACHED_TWICE);
    attached = TRUE;
    netDriverSem = ThreadAllocSem(1);
    listSem = ThreadAllocSem(1);
    defaultDomainName[0] = '\0';
    if (InitFileReadStringBuffer(initCategory, initKeyDomain,
				 defaultDomainName,
				 (InitFileReadFlags) (NL_MAX_DOMAIN_NAME_LENGTH + 1),
				 &size))
	EC_WARNING(WARNING_NO_DEFAULT_DOMAIN);
    driversSeen = 0;
    InitFileEnumStringSection(initCategory, initKeyDrivers, 0,
			      NetInitDriverLaunch, &driversSeen);
    if (!driversSeen) {
	/* no "InitDrivers" key: "Net Driver not loaded", the library is
	 * not loaded (and the geode that imports it cannot load either) */
	NetFreeDrivers();
	if (domainBlock) {
	    MemFree(domainBlock);
	    domainBlock = 0;
	    domainCount = 0;
	}
	if (driverBlock) {
	    MemFree(driverBlock);
	    driverBlock = 0;
	}
	ThreadFreeSem(netDriverSem);
	ThreadFreeSem(listSem);
	netDriverSem = listSem = 0;
	attached = FALSE;
	return TRUE;
    }
    return FALSE;
}
