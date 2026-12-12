/*
 * mega.h -- inside the EGA monochrome driver (mega.geo): the C device
 * part beside the mega*.asm, on the monochrome part of Dumb/DumbCom
 * (the asm took dumbcomUtils.asm and dumbcomPalette.asm too) and the C
 * vidcom.
 *
 * 640x350 in 2 colors (BIOS mode 0Fh), drawn into plane 0 only (the
 * map mask), the lines one after the other at A000h.
 */
#ifndef MEGA_H
#define MEGA_H

#include "dumbcom.h"

/* megaStringTab.c: the devices, in VideoDevice order */
extern const char *const megaDeviceNames[];
extern const word megaNumDevices;
#define VD_MEGA		0
#define VD_MEGA_INVERSE	1

#endif /* MEGA_H */
