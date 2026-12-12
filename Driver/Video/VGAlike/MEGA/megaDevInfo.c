/*
 * megaDevInfo.c -- after megaDevInfo.asm: the device information
 * structure of the EGA monochrome driver: 640x350, one bit a pixel,
 * BMF_MONO, MEGA_DISPLAY_TYPE (the resolutions and the bytes a scan line
 * as the asm has them).
 */
#include "mega.h"

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    350, 640,			/* VDI_pageH, VDI_pageW */
    47, 64,			/* VDI_vRes, VDI_hRes */
    320,			/* VDI_bpScan (as the asm has it) */
    1, 1, 1,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    1,				/* VDI_wColTab */
    BMF_MONO,			/* VDI_bmFormat */
    (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
    (DAR_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1,
    VID_NO_DEVICE
};
