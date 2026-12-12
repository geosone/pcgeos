/*
 * mcgaStringTab.c -- after mcgaStringTab.asm: the device names of the
 * driver, in VideoDevice order, and the device table the kernel makes
 * the asm's DriverExtendedInfoTable resource of (CInclude/geosdriver.h;
 * no info table, as in the asm).
 */
#include "mcga.h"

const char *const mcgaDeviceNames[] = {
    "IBM MCGA: 640x480 Mono",		/* VD_IBM_MCGA */
    "VGA: 640x480 Mono",		/* VD_IBM_MVGA */
    "VGA: 640x480 Inverse Mono"		/* VD_IBM_MVGA_INVERSE */
};
const word mcgaNumDevices = sizeof(mcgaDeviceNames) / sizeof(mcgaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(mcgaDeviceNames) / sizeof(mcgaDeviceNames[0]), mcgaDeviceNames,
    NULL, 0
};
