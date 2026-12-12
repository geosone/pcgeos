/*
 * vga16StringTab.c -- after vga16StringTab.asm: the device names, in
 * the order of the VideoDevice enum, with their sizes (vesaWidth and
 * vesaHeight of vga16Admin.asm).  The DPI devices need the host
 * interface of the PM kernel, which Port32 has not: they are never
 * present.
 */
#include "vga16.h"

const Vga16Device vga16Devices[] = {
    { "VESA Compatible SuperVGA: 640x480 64K-color", 640, 480 },
    { "VESA Compatible SuperVGA: 800x600 64K-color", 800, 600 },
    { "VESA Compatible SuperVGA: 640x350 64K-color", 640, 350 },
    { "VESA Compatible SuperVGA: 640x400 64K-color", 640, 400 },
    { "VESA Compatible SuperVGA: 720x400 64K-color", 720, 400 },
    { "VESA Compatible SuperVGA: 800x480 64K-color", 800, 480 },
    { "VESA Compatible SuperVGA: 832x624 64K-color", 832, 624 },
    { "VESA Compatible SuperVGA: 848x480 64K-color", 848, 480 },
    { "VESA Compatible SuperVGA: 960x540 64K-color", 960, 540 },
    { "VESA Compatible SuperVGA: 960x600 64K-color", 960, 600 },
    { "VESA Compatible SuperVGA: 1024x600 64K-color", 1024, 600 },
    { "VESA Compatible SuperVGA: 1024x768 64K-color", 1024, 768 },
    { "VESA Compatible SuperVGA: 1152x864 64K-color", 1152, 864 },
    { "VESA Compatible SuperVGA: 1280x600 64K-color", 1280, 600 },
    { "VESA Compatible SuperVGA: 1280x720 64K-color", 1280, 720 },
    { "VESA Compatible SuperVGA: 1280x768 64K-color", 1280, 768 },
    { "VESA Compatible SuperVGA: 1280x800 64K-color", 1280, 800 },
    { "VESA Compatible SuperVGA: 1280x854 64K-color", 1280, 854 },
    { "VESA Compatible SuperVGA: 1280x960 64K-color", 1280, 960 },
    { "VESA Compatible SuperVGA: 1280x1024 64K-color", 1280, 1024 },
    { "VESA Compatible SuperVGA: 1360x768 64K-color", 1360, 768 },
    { "VESA Compatible SuperVGA: 1366x768 64K-color", 1366, 768 },
    { "VESA Compatible SuperVGA: 1400x1050 64K-color", 1400, 1050 },
    { "VESA Compatible SuperVGA: 1440x900 64K-color", 1440, 900 },
    { "VESA Compatible SuperVGA: 1600x900 64K-color", 1600, 900 },
    { "VESA Compatible SuperVGA: 1600x1024 64K-color", 1600, 1024 },
    { "VESA Compatible SuperVGA: 1600x1200 64K-color", 1600, 1200 },
    { "VESA Compatible SuperVGA: 1680x1050 64K-color", 1680, 1050 },
    { "VESA Compatible SuperVGA: 1920x1024 64K-color", 1920, 1024 },
    { "VESA Compatible SuperVGA: 1920x1080 64K-color", 1920, 1080 },
    { "VESA Compatible SuperVGA: 1920x1200 64K-color", 1920, 1200 },
    { "VESA Compatible SuperVGA: 1920x1440 64K-color", 1920, 1440 },
    { "VESA Compatible SuperVGA: 2048x1536 64K-color", 2048, 1536 },
    { "Basebox: 72 DPI 64K-color", 0, 0 },
    { "Basebox: 96 DPI 64K-color", 0, 0 },
    { "Basebox: 120 DPI 64K-color", 0, 0 }
};
const word vga16NumDevices = sizeof(vga16Devices) / sizeof(vga16Devices[0]);

/* the device table resource of the asm (DriverExtendedInfoTable,
 * VGA16StringTable, no info table), made by the kernel
 * (CInclude/geosdriver.h) */
const DriverDeviceTable DriverDevices = {
    sizeof(vga16Devices) / sizeof(vga16Devices[0]), &vga16Devices[0].VDE_name,
    NULL, sizeof(vga16Devices[0])
};
