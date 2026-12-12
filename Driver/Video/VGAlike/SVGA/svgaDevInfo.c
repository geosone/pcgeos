/*
 * svgaDevInfo.c -- after svgaDevInfo.asm: the device information
 * structure of the Super VGA 16-color driver: 800x600, 80 dpi, 4
 * planes of one bit, 16 colors, BMF_4BIT, SVGA_DISPLAY_TYPE.
 */
#include "svga.h"

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    600, 800,			/* VDI_pageH, VDI_pageW */
    80, 80,			/* VDI_vRes, VDI_hRes */
    400,			/* VDI_bpScan (as the asm has it) */
    4, 4, 1,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    18,				/* VDI_wColTab */
    BMF_4BIT,			/* VDI_bmFormat */
    (DS_LARGE << DT_DISP_SIZE_OFFSET) |
    (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_4,
    VID_NO_DEVICE
};
