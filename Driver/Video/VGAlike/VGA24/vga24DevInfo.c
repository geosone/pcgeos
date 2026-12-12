/*
 * vga24DevInfo.c -- after vga24DevInfo.asm: the device information
 * structure of the TrueColor driver.  The page size, resolution, bytes
 * a scan line and display type are set with the mode (vga24Admin.c).
 * As in the asm: no colors in a table, 16 bits (sic: the asm's value),
 * BMF_24BIT to the GEOS side.
 */
#include "vga24.h"

VIDEO_DRIVER_TABLE(0, 16, BMF_24BIT,
		   (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
		   (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB);
