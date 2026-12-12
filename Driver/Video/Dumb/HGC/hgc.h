/*
 * hgc.h -- inside the Hercules driver (hgc.geo): the C device part
 * beside the hgc*.asm, on the monochrome part of DumbCom and the C
 * vidcom.
 *
 * 720x348 in 2 colors: the 6845 at 3B4h programmed for graphics, the
 * lines in four banks of 2000h at B000h.
 */
#ifndef HGC_H
#define HGC_H

#include "dumbcom.h"

/* hgcConstant.def (dumbcomDevInfo.c) */
#define DUMB_SCREEN_PIXEL_WIDTH		720
#define DUMB_SCREEN_BYTE_WIDTH		90
#define DUMB_SCREEN_HEIGHT		348
#define DUMB_PHYSICAL_SCREEN_WIDTH	10
#define DUMB_PHYSICAL_SCREEN_HEIGHT	7
#define DUMB_DISPLAY_TYPE		((DS_STANDARD << DT_DISP_SIZE_OFFSET) | \
	(DAR_SQUISHED << DT_DISP_ASPECT_RATIO_OFFSET) | DC_GRAY_1)

/* hgcStringTab.c: the devices, in VideoDevice order */
extern const char *const hgcDeviceNames[];
extern const word hgcNumDevices;
#define VD_HERCULES_HGC		0
#define VD_HERCULES_HGC_COMPAT	1
#define VD_HERCULES_HGC_INVERSE	2

/* hgcTables.c: the BIOS data of the graphics mode (at 40:49h), the
 * 6845 registers 0 to 9 */
#define BIOS_DATA_LENGTH	30
#define CRTC_PARAMS_LENGTH	10
extern const byte hgcBIOSData[BIOS_DATA_LENGTH];
extern const byte hgcCRTCParams[CRTC_PARAMS_LENGTH];

#endif /* HGC_H */
