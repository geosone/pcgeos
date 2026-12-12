/*
 * vidcomInfo.c -- after vidcomInfo.asm: This file contains the code to
 * supply/return info about the specific video device being supported by
 * the driver.
 */
#include "vidcom.h"
#include <ghal.h>
#include <thread.h>
#include <sem.h>
#include <heap.h>
#include <lmem.h>

Boolean VidInit(void)
{
    if (!videoSem)
	videoSem = ThreadAllocSem(1);
    return VidDevInit();
}

void VidExit(void)
{
    VidResetXOR();
    VidUnderReset();
    VidDevExit();
    DriverTable.VDI_device = VID_NO_DEVICE;
    if (videoSem)
	ThreadFreeSem(videoSem);
    videoSem = 0;
}

/*
 * EnumerateDevice of the asm: the VideoDevice (the index * 2) of the
 * device whose name starts with `name', from the device table resource
 * the kernel made of the driver's DriverDevices (DEIS_resource,
 * CInclude/geosdriver.h); VID_NO_DEVICE if it is not there or the
 * driver has no table.
 */
static word VidEnumDevice(const char *name)
{
    MemHandle mh = DriverTable.VDI_common.DEIS_resource;
    DriverExtendedInfoTable *t;
    const word *names;
    const char *a, *b;
    word i, d = VID_NO_DEVICE;

    if (!mh || !name)
	return d;
    t = MemLock(mh);
    names = LMemDerefHandles(mh, t->DEIT_ChunkHandle);
    for (i = 0; i < t->DEIT_numDevices && d == VID_NO_DEVICE; i++) {
	for (a = name, b = LMemDerefHandles(mh, names[i]); *a && *a == *b;
	     a++, b++)
	    ;
	if (!*a)
	    d = (word) (i * 2);
    }
    MemUnlock(mh);
    return d;
}

Boolean VidSetDevice(DriverRegs *r)
{
    word d;

    if (VidDevSet(r->DR_dsSi)) {
	r->DR_ax = (word) DP_INVALID_DEVICE;
	return TRUE;
    }
    /* the device's number, as the asm kept it (the Video module selects
     * the name by it); a name not in the table (the host driver takes
     * "WxH" too): the device set before, else the first */
    d = VidEnumDevice(r->DR_dsSi);
    if (d != VID_NO_DEVICE)
	DriverTable.VDI_device = d;
    else if (DriverTable.VDI_device == VID_NO_DEVICE)
	DriverTable.VDI_device = 0;
    VidDevSetPtr(NULL);			/* start hidden, with the default */
    r->DR_ax = DP_PRESENT;
    return FALSE;
}
