/*
 * ega.h -- inside the EGA driver (ega.geo): the C device part beside the
 * ega*.asm, on the planar part of VGACom and the C vidcom.
 *
 * 640x350 in 16 colors (BIOS mode 10h), four planes of one bit a pixel
 * at A0000h as on the VGA.  The BIOS is called through ghal_dos_int, the
 * planes are ghal_phys_map'ed (vgacom.h).
 */
#ifndef EGA_H
#define EGA_H

#include "vgacom.h"

/* egaStringTab.c: the devices, in VideoDevice order */
extern const char *const egaDeviceNames[];
extern const word egaNumDevices;

#endif /* EGA_H */
