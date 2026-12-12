/*
 * megaStringTab.c -- after megaStringTab.asm: the device names of the
 * EGA monochrome driver, in VideoDevice order, and the device table the
 * kernel makes the asm's DriverExtendedInfoTable resource of
 * (CInclude/geosdriver.h; no info table, as in the asm).
 */
#include "mega.h"

const char *const megaDeviceNames[] = {
    "EGA: 640x350 Mono",			/* VD_MEGA */
    "EGA: 640x350 Inverse Mono"			/* VD_MEGA_INVERSE */
};
const word megaNumDevices = sizeof(megaDeviceNames) / sizeof(megaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(megaDeviceNames) / sizeof(megaDeviceNames[0]), megaDeviceNames,
    NULL, 0
};
