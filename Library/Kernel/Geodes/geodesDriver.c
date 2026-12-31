/*
 * geodesDriver.c -- drivers (after geodesDriver.asm, the driver parts of
 * geodesLoad.asm and geodesUtils.asm).
 *
 * A driver is a geode of type "driver" with a DriverInfoStruct, the
 * variable DriverTable (GM_driverTable).  Its strategy routine is a C
 * function (CInclude/geosdriver.h).
 *
 *   - Once a driver is loaded, its strategy routine gets DR_INIT with
 *     the geode handle in bx and the two words of appInfo in cx and dx
 *     (valueToPass1/2).  A carry fails the load with
 *     GLE_DRIVER_INIT_ERROR.  A driver that is also a system geode
 *     (GA_SYSTEM) joins the system driver list.
 *   - Before it is freed, it gets DR_EXIT, if it had DR_INIT.
 *   - GeodeExitSystemDrivers gives DR_EXIT to the system drivers, the
 *     last first (ExitSystemDrivers, for the shutdown).
 *
 * GeodeUseDriver loads a driver from its file (or uses it if it is
 * loaded); GeodeUseDriverPermName only uses a loaded one
 * (UseLibraryDriverCommon, geodesLibrary.c).
 *
 * Not yet: the strategy shortcuts of the default video, task and
 * keyboard drivers (defaultVideoStrategy and so on).
 */
#include "kernelC.h"
#include "geodesVariable.h"
#include "geodesConstant.h"
#include "geosmod.h"
#include <geosdriver.h>
#include "ghal.h"

#include <stdint.h>

#include <string.h>

static word systemDriverCount;

static void GeodeDriverDeviceTable(GeodeHandle gh);

DriverInfoStruct *GeodeDriverTable(GeodeHandle gh)
{
    GeodeCore *c = GeodeCoreOf(gh);

    return c ? (DriverInfoStruct *)
	       ((const GeosModuleInfo *) c->GC_info)->GM_driverTable : NULL;
}

GeodeLoadError GeodeInitDriver(GeodeHandle gh, dword appInfo)
{
    DriverInfoStruct *dis = GeodeDriverTable(gh);
    GeodeCore *c = GeodeCoreOf(gh);
    DriverRegs r;

    if (!dis || !dis->DIS_strategy)
	return GLE_NOT_GEOS_EXECUTABLE_FILE;
    GeodeDriverDeviceTable(gh);
    memset(&r, 0, sizeof(r));
    r.DR_bx = gh;
    r.DR_cx = appInfo >> 16;
    r.DR_dx = appInfo & 0xffff;
    if (DriverCall(dis, DR_INIT, &r))
	return GLE_DRIVER_INIT_ERROR;
    c = GeodeCoreOf(gh);
    c->GC_attrs |= GA_DRIVER_INITIALIZED;
    if ((c->GC_attrs & GA_SYSTEM) && systemDriverCount < MAX_SYSTEM_DRIVERS)
	systemDriverList[systemDriverCount++] = gh;
    return GLE_OK;
}

void GeodeExitDriver(GeodeHandle gh)
{
    GeodeCore *c = GeodeCoreOf(gh);
    DriverInfoStruct *dis = GeodeDriverTable(gh);
    DriverRegs r;
    word i;

    if (!c || !(c->GC_attrs & GA_DRIVER_INITIALIZED))
	return;
    c->GC_attrs &= ~GA_DRIVER_INITIALIZED;
    for (i = 0; i < systemDriverCount; i++)
	if (systemDriverList[i] == gh) {
	    memmove(&systemDriverList[i], &systemDriverList[i + 1],
		    (systemDriverCount - i - 1) * sizeof(GeodeHandle));
	    systemDriverCount--;
	    break;
	}
    for (i = 0; i < sizeof(defaultDrivers) / sizeof(defaultDrivers[0]); i++)
	if (defaultDrivers[i] == gh)
	    defaultDrivers[i] = 0;
    memset(&r, 0, sizeof(r));
    DriverCall(dis, DR_EXIT, &r);
}

void GeodeExitSystemDrivers(void)
{
    GeodeLock();
    while (systemDriverCount)
	GeodeExitDriver(systemDriverList[systemDriverCount - 1]);
    GeodeUnlock();
}

GeodeHandle GeodeUseDriver(const char *name, word protoMajor,
			   word protoMinor, GeodeLoadError *err)
{
    return GeodeUseCommon(name, FALSE, GA_DRIVER, protoMajor, protoMinor,
			  err);
}

GeodeHandle GeodeUseDriverPermName(const char *pname, word protoMajor,
				   word protoMinor, GeodeLoadError *err)
{
    return GeodeUseCommon(pname, TRUE, GA_DRIVER, protoMajor, protoMinor,
			  err);
}

void GeodeFreeDriver(GeodeHandle gh)
{
    GeodeCore *c;

    GeodeLock();
    c = GeodeCoreOf(gh);
    if (!c)
	KernelFatal(GEODE_NOT_LOADED);
    if (!(c->GC_attrs & GA_DRIVER))
	KernelFatal(GEODE_FREE_DRIVER_NOT_DRIVER);
    if (!--c->GC_refCount)
	GeodeFreeLow(gh);
    GeodeUnlock();
}

GeodeHandle GeodeGetDefaultDriver(GeodeDefaultDriverType type)
{
    if ((type & 1) || type > GDDT_TASK)
	KernelFatal(GEODE_GET_DEF_DRIVER_BAD_TYPE);
    return defaultDrivers[type / 2];
}

void GeodeSetDefaultDriver(GeodeDefaultDriverType type, GeodeHandle gh)
{
    if ((type & 1) || type > GDDT_TASK)
	KernelFatal(GEODE_SET_DEF_DRIVER_BAD_TYPE);
    defaultDrivers[type / 2] = gh;
}

/* ---------------------------------------------------------------------
 * Device tables (Port32/ABI.md 7.2).  The asm's extended drivers had a
 * DriverExtendedInfoTable resource, its handle in DEIS_resource; a C
 * driver has the variable DriverDevices (a DriverDeviceTable), of which
 * the kernel makes that resource.
 * ------------------------------------------------------------------- */

/* p, a pointer held in the module's data, as an address: + base for an
 * inspected module (whose data hold addresses from 0) */
#define DEV_AT(p, base)	((const void *) ((uintptr_t) (p) + (base)))

/*
 * The DOS16 resource of a device table: an LMem block with a
 * DriverExtendedInfoTable header, a chunk with the chunk handles of the
 * names (a 0 after the last, as the asm's tables had), a chunk per name
 * and the info words (DEIT_infoTable: their offset in the block, 0 if
 * the driver has none), unlocked, owned by `owner'.
 */
static MemHandle DeviceTableBlock(const DriverDeviceTable *t, uintptr_t base,
				  GeodeHandle owner)
{
    const byte *names = DEV_AT(t->DDT_names, base);
    word stride = t->DDT_stride ? t->DDT_stride : sizeof(const char *);
    MemHandle mh;
    DriverExtendedInfoTable *h;
    ChunkHandle tab, info = 0;
    word i, n = t->DDT_numDevices;

    mh = MemAllocLMem(LMEM_TYPE_GENERAL, sizeof(DriverExtendedInfoTable));
    if (!mh)
	return 0;
    MemLock(mh);
    tab = LMemAlloc(mh, (word) ((n + 1) * sizeof(word)));
    for (i = 0; i < n; i++) {
	const char *s = DEV_AT(*(const char *const *) (names + i * stride),
			       base);
	word len = (word) (strlen(s) + 1);
	ChunkHandle ch = LMemAlloc(mh, len);

	memcpy(LMemDerefHandles(mh, ch), s, len);
	((word *) LMemDerefHandles(mh, tab))[i] = ch;
    }
    ((word *) LMemDerefHandles(mh, tab))[n] = 0;
    if (t->DDT_info) {
	info = LMemAlloc(mh, (word) (n * sizeof(word)));
	memcpy(LMemDerefHandles(mh, info), DEV_AT(t->DDT_info, base),
	       n * sizeof(word));
    }
    h = MemDeref(mh);
    h->DEIT_numDevices = n;
    h->DEIT_ChunkHandle = tab;
    h->DEIT_infoTable = info ?
	(word) ((byte *) LMemDerefHandles(mh, info) - (byte *) h) : 0;
    MemUnlock(mh);
    HandleModifyOwner(mh, owner);
    return mh;
}

/*
 * GeodeInitDriver, before DR_INIT: an extended driver's device table as
 * the resource in DEIS_resource (what glue's relocation of the
 * resource's ID did), owned by the driver and freed with it.
 */
static void GeodeDriverDeviceTable(GeodeHandle gh)
{
    GeodeCore *c = GeodeCoreOf(gh);
    DriverExtendedInfoStruct *dis =
	(DriverExtendedInfoStruct *) GeodeDriverTable(gh);
    const DriverDeviceTable *t;

    if (!c || !dis ||
	!(dis->DEIS_common.DIS_driverAttributes & DA_HAS_EXTENDED_INFO) ||
	dis->DEIS_resource)
	return;
    t = ghal_module_symbol(c->GC_module, "DriverDevices");
    if (t)
	dis->DEIS_resource = DeviceTableBlock(t, 0, gh);
}

/* the whole of a file (ghal_mem), *size its length; NULL if unreadable */
static byte *ReadWholeFile(FileHandle fh, dword *size)
{
    dword n = FileSize(fh), done;
    byte *buf;
    word chunk;

    if (!n || n > (16ul << 20))
	return NULL;
    buf = ghal_mem_alloc(n, 0);
    if (!buf)
	return NULL;
    FilePos(fh, 0, FILE_POS_START);
    for (done = 0; done < n; done += chunk) {
	chunk = n - done > 0x8000 ? 0x8000 : (word) (n - done);
	if (FileRead(fh, buf + done, chunk, FALSE) != chunk) {
	    ghal_mem_free(buf);
	    return NULL;
	}
    }
    *size = n;
    return buf;
}

MemHandle DriverFileDeviceTable(FileHandle fh, word *driverType)
{
    dword size;
    byte *img = ReadWholeFile(fh, &size);
    ghal_module *m;
    const GeosModuleInfo *gm;
    const DriverExtendedInfoStruct *dis;
    const DriverDeviceTable *t;
    uintptr_t base;
    MemHandle mh = 0;

    *driverType = 0;
    if (!img)
	return 0;
    if (ghal_module_inspect(img, size, &m) == GHAL_OK) {
	gm = ghal_module_symbol(m, "__geos_module");
	dis = ghal_module_symbol(m, "DriverTable");
	t = ghal_module_symbol(m, "DriverDevices");
	/* the data hold addresses from 0: where the module's 0 is, from
	 * DriverTable's address and what __geos_module holds of it */
	if (gm && gm->GM_magic == GEOS_MODULE_MAGIC &&
	    gm->GM_version == GEOS_MODULE_VERSION && dis && t &&
	    (gm->GM_attrs & GA_DRIVER) &&
	    (uintptr_t) gm->GM_driverTable <= (uintptr_t) dis &&
	    (dis->DEIS_common.DIS_driverAttributes & DA_HAS_EXTENDED_INFO)) {
	    base = (uintptr_t) dis - (uintptr_t) gm->GM_driverTable;
	    *driverType = dis->DEIS_common.DIS_driverType;
	    mh = DeviceTableBlock(t, base, GeodeGetProcessHandle());
	}
	ghal_module_unload(m);
    }
    ghal_mem_free(img);
    return mh;
}
