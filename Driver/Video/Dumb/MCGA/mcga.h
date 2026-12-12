/*
 * mcga.h -- inside the MCGA driver (mcga.geo): the C device part beside
 * the mcga*.asm, on the monochrome part of DumbCom and the C vidcom.
 *
 * 640x480 in 2 colors (BIOS mode 11h), the lines one after the other
 * at A000h; on an MCGA or a VGA.
 */
#ifndef MCGA_H
#define MCGA_H

#include "dumbcom.h"

/* mcgaConstant.def (dumbcomDevInfo.c) */
#define DUMB_SCREEN_PIXEL_WIDTH		640
#define DUMB_SCREEN_BYTE_WIDTH		80
#define DUMB_SCREEN_HEIGHT		480
#define DUMB_PHYSICAL_SCREEN_WIDTH	12
#define DUMB_PHYSICAL_SCREEN_HEIGHT	9
#define DUMB_DISPLAY_TYPE		((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
	(DAR_NORMAL << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1)

/* mcgaStringTab.c: the devices, in VideoDevice order */
extern const char *const mcgaDeviceNames[];
extern const word mcgaNumDevices;
#define VD_IBM_MCGA		0
#define VD_IBM_MVGA		1
#define VD_IBM_MVGA_INVERSE	2

#endif /* MCGA_H */
