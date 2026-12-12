/*
 * vga15StringTab.c -- after vga15StringTab.asm: the device names, in
 * the order of the VideoDevice enum, with their VESA modes, sizes,
 * resolutions and display types (VidTestVGA15 ... and the vesaWidth,
 * vesaHeight, vesaHres and vesaDtype tables of vga15Admin.asm).
 */
#include "vga15.h"

#define VGA_DT	((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB)
#define SVGA_DT	((DS_LARGE << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB)

const Vga15Device vga15Devices[] = {
    { "VESA Compatible SuperVGA: 640x480 32K-color", 0x110, 640, 480, 72,
      VGA_DT },
    { "VESA Compatible SuperVGA: 800x600 32K-color", 0x113, 800, 600, 80,
      SVGA_DT },
    { "VESA Compatible SuperVGA: 1024x768 32K-color", 0x116, 1024, 768,
      102, SVGA_DT },
    { "VESA Compatible SuperVGA: 1280x1024 32K-color", 0x119, 1280, 1024,
      136, SVGA_DT }
};
const word vga15NumDevices = sizeof(vga15Devices) / sizeof(vga15Devices[0]);

/* the device table resource of the asm (DriverExtendedInfoTable, no info
 * table), made by the kernel (CInclude/geosdriver.h) */
const DriverDeviceTable DriverDevices = {
    sizeof(vga15Devices) / sizeof(vga15Devices[0]), &vga15Devices[0].VDE_name,
    NULL, sizeof(vga15Devices[0])
};
