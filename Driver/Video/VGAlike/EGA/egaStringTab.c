/*
 * egaStringTab.c -- after egaStringTab.asm: the device names of the EGA
 * driver, in VideoDevice order, and the device table the kernel makes
 * the asm's DriverExtendedInfoTable resource of (CInclude/geosdriver.h;
 * no info table, as in the asm).
 */
#include "ega.h"

const char *const egaDeviceNames[] = {
    "EGA: 640x350 16-color",			/* VD_EGA */
    "EGA Compatible: 640x350 16-color"		/* VD_EGA_COMPAT */
};
const word egaNumDevices = sizeof(egaDeviceNames) / sizeof(egaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(egaDeviceNames) / sizeof(egaDeviceNames[0]), egaDeviceNames,
    NULL, 0
};
