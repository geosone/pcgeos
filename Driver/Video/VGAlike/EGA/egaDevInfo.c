/*
 * egaDevInfo.c -- after egaDevInfo.asm: the device information structure
 * of the EGA driver: 640x350, 64x47 dpi, 4 planes of one bit, 16 colors,
 * BMF_4BIT, EGA_DISPLAY_TYPE (squished, 4-bit color).
 */
#include "ega.h"

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    350, 640,			/* VDI_pageH, VDI_pageW */
    47, 64,			/* VDI_vRes, VDI_hRes */
    320,			/* VDI_bpScan (as the asm has it) */
    4, 4, 1,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    6,				/* VDI_wColTab */
    BMF_4BIT,			/* VDI_bmFormat */
    (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
    (DAR_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_COLOR_4,
    VID_NO_DEVICE
};
