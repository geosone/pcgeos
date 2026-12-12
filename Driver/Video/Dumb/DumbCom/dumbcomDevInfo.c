/*
 * dumbcomDevInfo.c -- after dumbcomDevInfo.asm: the device information
 * structure of a monochrome driver: one bit a pixel, BMF_MONO, the size
 * and the resolution of the driver's screen.  The driver's header
 * (DUMB_DRIVER_H, given by its CMakeLists.txt) has the asm's constants:
 * DUMB_SCREEN_PIXEL_WIDTH, DUMB_SCREEN_HEIGHT, DUMB_SCREEN_BYTE_WIDTH,
 * DUMB_PHYSICAL_SCREEN_WIDTH / _HEIGHT (inches), DUMB_DISPLAY_TYPE.
 */
#include DUMB_DRIVER_H

VideoDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(VidStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_VIDEO }, 0 },
    DT_RASTER_DISPLAY,		/* VDI_tech */
    1, 0,			/* VDI_verMaj, VDI_verMin */
    DUMB_SCREEN_HEIGHT, DUMB_SCREEN_PIXEL_WIDTH,	/* VDI_pageH, W */
    DUMB_SCREEN_HEIGHT / DUMB_PHYSICAL_SCREEN_HEIGHT,	/* VDI_vRes */
    DUMB_SCREEN_PIXEL_WIDTH / DUMB_PHYSICAL_SCREEN_WIDTH, /* VDI_hRes */
    DUMB_SCREEN_BYTE_WIDTH,	/* VDI_bpScan */
    1, 1, 1,			/* VDI_nColors, VDI_nPlanes, VDI_nBits */
    1,				/* VDI_wColTab */
    BMF_MONO,			/* VDI_bmFormat */
    DUMB_DISPLAY_TYPE,
    VID_NO_DEVICE
};
