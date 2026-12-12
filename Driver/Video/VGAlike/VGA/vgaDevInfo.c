/*
 * vgaDevInfo.c -- after vgaDevInfo.asm: the device information
 * structure of the standard VGA driver: 640x480, 64 dpi, 4 planes of
 * one bit, 16 colors, BMF_4BIT, VGA_DISPLAY_TYPE.
 */
#include "vga.h"

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    480, 640,			/* VDI_pageH, VDI_pageW */
    64, 64,			/* VDI_vRes, VDI_hRes */
    320,			/* VDI_bpScan (as the asm has it) */
    4, 4, 1,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    18,				/* VDI_wColTab */
    BMF_4BIT,			/* VDI_bmFormat */
    (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
    (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_4,
    VID_NO_DEVICE
};
