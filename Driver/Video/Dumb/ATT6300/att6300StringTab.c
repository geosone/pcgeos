/*
 * att6300StringTab.c -- after att6300StringTab.asm: the device names of the
 * driver, in VideoDevice order, and the device table the kernel makes
 * the asm's DriverExtendedInfoTable resource of (CInclude/geosdriver.h;
 * no info table, as in the asm).
 */
#include "att6300.h"

const char *const att6300DeviceNames[] = {
    "AT&T 6300: 640x400 Mono",		/* VD_ATT6300 */
    "GridPad: 640x400 Mono",		/* VD_GRIDPAD */
    "Toshiba 3100: 640x400 Mono"		/* VD_TOSHIBA_3100 */
};
const word att6300NumDevices = sizeof(att6300DeviceNames) / sizeof(att6300DeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(att6300DeviceNames) / sizeof(att6300DeviceNames[0]), att6300DeviceNames,
    NULL, 0
};
