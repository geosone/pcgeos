/*
 * cga.h -- inside the CGA driver (cga.geo): the C device part beside
 * the cga*.asm, on the monochrome part of DumbCom and the C vidcom.
 *
 * 640x200 in 2 colors (BIOS mode 6), the odd lines in the second bank
 * at B800h + 2000h; the colored devices set the foreground color of
 * the BIOS palette, the inverse one draws black as 1s.
 */
#ifndef CGA_H
#define CGA_H

#include "dumbcom.h"

/* cgaConstant.def (dumbcomDevInfo.c) */
#define DUMB_SCREEN_PIXEL_WIDTH		640
#define DUMB_SCREEN_BYTE_WIDTH		80
#define DUMB_SCREEN_HEIGHT		200
#define DUMB_PHYSICAL_SCREEN_WIDTH	10
#define DUMB_PHYSICAL_SCREEN_HEIGHT	7
#define DUMB_DISPLAY_TYPE		((DS_TINY << DT_DISP_SIZE_OFFSET) | \
	(DAR_VERY_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1)

/* cgaStringTab.c: the devices, in VideoDevice order */
extern const char *const cgaDeviceNames[];
extern const word cgaNumDevices;
#define VD_CGA		0
#define VD_CGA_BW	15
#define VD_CGA_COMPAT	16
#define VD_CGA_INVERSE	17

#endif /* CGA_H */
