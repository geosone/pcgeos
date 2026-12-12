/*
 * vga8StringTab.c -- after vga8StringTab.asm: the device names of the
 * VESA 256-color driver in VideoDevice order, with the VESA mode of each
 * (vga8Tables.asm, vidSetRoutines: VidSet640x480 ...), and the device
 * table the kernel makes the asm's DriverExtendedInfoTable resource of
 * (CInclude/geosdriver.h; no info table, as in the asm).  The TV device
 * (640x400) is commented out in the asm too.
 */
#include "vga8.h"

const Vga8Device vga8Devices[] = {
    { "VESA Compatible SuperVGA: 640x480 256-color", 0x101 },
    { "VESA Compatible SuperVGA: 800x600 256-color", 0x103 },
    { "VESA Compatible SuperVGA: 1024x768 256-color", 0x105 },
    { "VESA Compatible SuperVGA: 1280x1024 256-color", 0x107 }
};
const word vga8NumDevices = sizeof(vga8Devices) / sizeof(vga8Devices[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(vga8Devices) / sizeof(vga8Devices[0]), &vga8Devices[0].VDE_name,
    NULL, sizeof(vga8Devices[0])
};
