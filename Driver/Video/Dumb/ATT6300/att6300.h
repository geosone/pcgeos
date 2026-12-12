/*
 * att6300.h -- inside the AT&T 6300 driver (att6300.geo): the C device
 * part beside the att6300*.asm (its DOS path, not the NT one), on the
 * monochrome part of DumbCom and the C vidcom.
 *
 * 640x400 in 2 colors (BIOS mode 40h, the Toshiba 3100 74h), the lines
 * in four banks of 2000h at B800h; the GridPad draws black as 1s.
 */
#ifndef ATT6300_H
#define ATT6300_H

#include "dumbcom.h"

/* att6300Constant.def (dumbcomDevInfo.c) */
#define DUMB_SCREEN_PIXEL_WIDTH		640
#define DUMB_SCREEN_BYTE_WIDTH		80
#define DUMB_SCREEN_HEIGHT		400
#define DUMB_PHYSICAL_SCREEN_WIDTH	10
#define DUMB_PHYSICAL_SCREEN_HEIGHT	7
#define DUMB_DISPLAY_TYPE		((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
	(DAR_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1)

/* att6300StringTab.c: the devices, in VideoDevice order */
extern const char *const att6300DeviceNames[];
extern const word att6300NumDevices;
#define VD_ATT6300		0
#define VD_GRIDPAD		1
#define VD_TOSHIBA_3100		2

#endif /* ATT6300_H */
