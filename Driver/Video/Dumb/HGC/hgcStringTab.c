/*
 * hgcStringTab.c -- after hgcStringTab.asm: the device names of the
 * driver, in VideoDevice order, and the device table the kernel makes
 * the asm's DriverExtendedInfoTable resource of (CInclude/geosdriver.h;
 * no info table, as in the asm).
 */
#include "hgc.h"

const char *const hgcDeviceNames[] = {
    "Hercules HGC: 720x348 Mono",		/* VD_HERCULES_HGC */
    "Hercules HGC Compatible: 720x348 Mono",		/* VD_HERCULES_HGC_COMPAT */
    "Hercules HGC: 720x348 Inverse Mono"		/* VD_HERCULES_HGC_INVERSE */
};
const word hgcNumDevices = sizeof(hgcDeviceNames) / sizeof(hgcDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(hgcDeviceNames) / sizeof(hgcDeviceNames[0]), hgcDeviceNames,
    NULL, 0
};
