/*
 * vga24StringTab.c -- after vga24StringTab.asm: the device names, in
 * the order of the VideoDevice enum, with their VESA modes, sizes,
 * resolutions and display types (VidTestVGA24 ... and the vesaWidth,
 * vesaHeight, vesaHres and vesaDtype tables of vga24Admin.asm).
 */
#include "vga24.h"

#define VGA_DT	((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB)
#define SVGA_DT	((DS_LARGE << DT_DISP_SIZE_OFFSET) | \
		 (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB)

const Vga24Device vga24Devices[] = {
    { "VESA Compatible SuperVGA: 640x480 TrueColor", 0x112, 640, 480, 72,
      VGA_DT },
    { "VESA Compatible SuperVGA: 800x600 TrueColor", 0x115, 800, 600, 80,
      SVGA_DT },
    { "VESA Compatible SuperVGA: 1024x768 TrueColor", 0x118, 1024, 768,
      102, SVGA_DT },
    { "VESA Compatible SuperVGA: 1280x1024 TrueColor", 0x11b, 1280, 1024,
      136, SVGA_DT }
};
const word vga24NumDevices = sizeof(vga24Devices) / sizeof(vga24Devices[0]);

/* the device table resource of the asm (DriverExtendedInfoTable, no info
 * table), made by the kernel (CInclude/geosdriver.h) */
const DriverDeviceTable DriverDevices = {
    sizeof(vga24Devices) / sizeof(vga24Devices[0]), &vga24Devices[0].VDE_name,
    NULL, sizeof(vga24Devices[0])
};
