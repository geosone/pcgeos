/*
 * vga15DevInfo.c -- after vga15DevInfo.asm: the device information
 * structure of the 32K-color driver.  The page size, resolution, bytes
 * a scan line and display type are set with the mode (vga15Admin.c).
 * As in the asm: no colors in a table, 15 bits, BMF_24BIT to the GEOS
 * side.
 */
#include "vga15.h"

VIDEO_DRIVER_TABLE(0, 15, BMF_24BIT,
		   (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
		   (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB);
