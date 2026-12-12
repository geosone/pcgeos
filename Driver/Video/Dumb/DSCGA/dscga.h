/*
 * dscga.h -- inside the double-scan CGA driver (dscga.geo): the C device
 * part beside the dscga*.asm, on the monochrome part of DumbCom and the
 * C vidcom.
 *
 * 640x400 in 2 colors (BIOS mode 40h), the lines in four banks of
 * 2000h at B800h, black drawn as 1s.
 */
#ifndef DSCGA_H
#define DSCGA_H

#include "dumbcom.h"

/* dscgaConstant.def (dumbcomDevInfo.c) */
#define DUMB_SCREEN_PIXEL_WIDTH		640
#define DUMB_SCREEN_BYTE_WIDTH		80
#define DUMB_SCREEN_HEIGHT		400
#define DUMB_PHYSICAL_SCREEN_WIDTH	8
#define DUMB_PHYSICAL_SCREEN_HEIGHT	5
#define DUMB_DISPLAY_TYPE		((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
	(DAR_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1)

/* dscgaStringTab.c: the devices, in VideoDevice order */
extern const char *const dscgaDeviceNames[];
extern const word dscgaNumDevices;
#define VD_DSCGA		0

#endif /* DSCGA_H */
