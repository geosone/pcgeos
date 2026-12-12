/*
 * cgaStringTab.c -- after cgaStringTab.asm: the device names of the
 * CGA driver, in VideoDevice order, and the device table the kernel
 * makes the asm's DriverExtendedInfoTable resource of
 * (CInclude/geosdriver.h; no info table, as in the asm).
 */
#include "cga.h"

const char *const cgaDeviceNames[] = {
    "CGA: 640x200 Mono",			/* VD_CGA */
    "CGA: 640x200 Black & Dark Blue",		/* VD_CGA_BDB */
    "CGA: 640x200 Black & Dark Green",		/* VD_CGA_BDG */
    "CGA: 640x200 Black & Dark Cyan",		/* VD_CGA_BDC */
    "CGA: 640x200 Black & Dark Red",		/* VD_CGA_BDR */
    "CGA: 640x200 Black & Dark Violet",		/* VD_CGA_BDV */
    "CGA: 640x200 Black & Brown",		/* VD_CGA_BB */
    "CGA: 640x200 Black & Light Grey",		/* VD_CGA_BLGy */
    "CGA: 640x200 Black & Dark Grey",		/* VD_CGA_BDGy */
    "CGA: 640x200 Black & Light Blue",		/* VD_CGA_BLB */
    "CGA: 640x200 Black & Light Green",		/* VD_CGA_BLG */
    "CGA: 640x200 Black & Light Cyan",		/* VD_CGA_BLC */
    "CGA: 640x200 Black & Light Red",		/* VD_CGA_BLR */
    "CGA: 640x200 Black & Light Violet",	/* VD_CGA_BLV */
    "CGA: 640x200 Black & Yellow",		/* VD_CGA_BY */
    "CGA: 640x200 Black & White",		/* VD_CGA_BW */
    "CGA Compatible: 640x200 Mono",		/* VD_CGA_COMPAT */
    "CGA: 640x200 Inverse Mono"			/* VD_CGA_INVERSE */
};
const word cgaNumDevices = sizeof(cgaDeviceNames) / sizeof(cgaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(cgaDeviceNames) / sizeof(cgaDeviceNames[0]), cgaDeviceNames,
    NULL, 0
};
