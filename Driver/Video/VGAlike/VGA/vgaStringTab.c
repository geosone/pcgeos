/*
 * vgaStringTab.c -- after vgaStringTab.asm: the device names of the
 * standard VGA driver, in VideoDevice order, and the device table the
 * kernel makes the asm's DriverExtendedInfoTable resource of
 * (CInclude/geosdriver.h; no info table, as in the asm).
 */
#include "vga.h"

const char *const vgaDeviceNames[] = {
    "VGA: 640x480 16-color",			/* VD_VGA */
    "VGA: 640x480 16-level grayscale",		/* VD_VGA_16_GRAY */
    "VGA: 640x480 8-level grayscale",		/* VD_VGA_8_GRAY */
    "VGA: 640x480 4-level grayscale",		/* VD_VGA_4_GRAY */
    "VGA: 640x480 16-color II"			/* VD_VGA_II */
};
const word vgaNumDevices = sizeof(vgaDeviceNames) / sizeof(vgaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(vgaDeviceNames) / sizeof(vgaDeviceNames[0]), vgaDeviceNames,
    NULL, 0
};
