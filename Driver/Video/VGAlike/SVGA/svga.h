/*
 * svga.h -- inside the Super VGA 16-color driver (svga.geo): the C
 * device part beside the svga*.asm, on the planar part of VGACom and
 * the C vidcom.
 *
 * 800x600 in 16 colors, four planes as the VGA's 640x480, a line of 100
 * bytes; set by the BIOS of the board (the VESA BIOS's old mode 6Ah or
 * a chipset's own mode number), found by the chipset tests of
 * svgaAdmin.asm.  The BIOS is called through ghal_dos_int, the ports
 * through ghal_io, the BIOS ROM read through ghal_phys_map.
 */
#ifndef SVGA_H
#define SVGA_H

#include "vgacom.h"

/* svgaStringTab.c: the devices, in VideoDevice order */
extern const char *const svgaDeviceNames[];
extern const word svgaNumDevices;

#endif /* SVGA_H */
