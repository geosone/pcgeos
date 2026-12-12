/*
 * vga.h -- inside the standard VGA driver (vga.geo): the C device part
 * beside the vga*.asm, on the planar part of VGACom and the C vidcom.
 *
 * 640x480 in 16 colors (BIOS mode 12h), with the standard palette or
 * the grey and "II" palettes of the other devices.  The BIOS is called
 * through ghal_dos_int, the planes are ghal_phys_map'ed (vgacom.h).
 */
#ifndef VGA_H
#define VGA_H

#include "vgacom.h"

/* vgaStringTab.c: the devices, in VideoDevice order */
extern const char *const vgaDeviceNames[];
extern const word vgaNumDevices;

#endif /* VGA_H */
