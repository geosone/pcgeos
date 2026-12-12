/*
 * vga16DevInfo.c -- after vga16DevInfo.asm: the device information
 * structure for the 16 bit SuperVGA cards.  The page size, resolution,
 * bytes a scan line and display type are set with the mode
 * (vga16Admin.c).  As in the asm: 16 colors, 16 bits, BMF_24BIT to the
 * GEOS side.
 */
#include "vga16.h"

VIDEO_DRIVER_TABLE(16, 16, BMF_24BIT,
		   (DS_STANDARD << DT_DISP_SIZE_OFFSET) |
		   (DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_CF_RGB);
