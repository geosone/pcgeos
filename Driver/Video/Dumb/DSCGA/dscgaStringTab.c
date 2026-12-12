/*
 * dscgaStringTab.c -- after dscgaStringTab.asm: the device names of the
 * driver, in VideoDevice order, and the device table the kernel makes
 * the asm's DriverExtendedInfoTable resource of (CInclude/geosdriver.h;
 * no info table, as in the asm).
 */
#include "dscga.h"

const char *const dscgaDeviceNames[] = {
    "Double-Scan CGA: 640x400 Mono"		/* VD_DSCGA */
};
const word dscgaNumDevices = sizeof(dscgaDeviceNames) / sizeof(dscgaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(dscgaDeviceNames) / sizeof(dscgaDeviceNames[0]), dscgaDeviceNames,
    NULL, 0
};
