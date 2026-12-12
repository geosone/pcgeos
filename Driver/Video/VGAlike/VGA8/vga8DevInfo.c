/*
 * vga8DevInfo.c -- after vga8DevInfo.asm: the device information
 * structure of the VESA 256-color driver: 8 bits a pixel in one plane,
 * BMF_8BIT, VGA8_DISPLAY_TYPE; the size, resolution and display type
 * are the mode's (VidSetVESA, vga8Admin.c).
 */
#include "vga8.h"

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    480, 640,			/* VDI_pageH, VDI_pageW */
    80, 80,			/* VDI_vRes, VDI_hRes */
    640,			/* VDI_bpScan */
    8, 1, 8,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    18,				/* VDI_wColTab */
    BMF_8BIT,			/* VDI_bmFormat */
    (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
    (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_8,
    VID_NO_DEVICE
};
