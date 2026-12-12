/*
 * svgaStringTab.c -- after svgaStringTab.asm: the device names of the
 * Super VGA 16-color driver, in VideoDevice order, and the device table
 * the kernel makes the asm's DriverExtendedInfoTable resource of
 * (CInclude/geosdriver.h; no info table, as in the asm).
 */
#include "svga.h"

const char *const svgaDeviceNames[] = {
    "VESA Compatible Super VGA: 800x600 16-color",	/* VD_VESA_800 */
    "Everex Viewpoint VGA: 800x600 16-color",		/* VD_EVEREX_VP800 */
    "Headland (Video 7) V7VGA: 800x600 16-color",	/* VD_HEADLAND_800 */
    "Oak Technologies VGA: 800x600 16-color",		/* VD_OAK_800 */
    "Ahead Wizard/Deluxe VGA: 800x600 16-color",	/* VD_AHEAD_800 */
    "ATI VGA Wonder: 800x600 16-color",			/* VD_ATI_800 */
    "MaxLogic MaxVGA: 800x600 16-color",		/* VD_MAXLOGIC_800 */
    "Boca Research 1024VGA: 800x600 16-color",		/* VD_CHIPS_800 */
    "Genoa SuperVGA: 800x600 16-color",			/* VD_GENOA_800 */
    "Trident Compatible TVGA: 800x600 16-color",	/* VD_TVGA_800 */
    "Tseng Labs Compatible VGA: 800x600 16-color",	/* VD_TSENG_800 */
    "Paradise VGA: 800x600 16-color",			/* VD_PARADISE_800 */
    "Zymos POACH51 VGA: 800x600 16-color",		/* VD_ZYMOS_POACH51 */
    "Orchid ProDesigner VGA: 800x600 16-color",		/* VD_ORCHID_PRO_800 */
    "Quadram Spectra VGA: 800x600 16-color",		/* VD_QUADRAM_SPECTRA */
    "SOTA VGA/16: 800x600 16-color",			/* VD_SOTA */
    "STB VGA Extra: 800x600 16-color",			/* VD_STB */
    "Cirrus Logic Compatible VGA: 800x600 16-color",	/* VD_CIRRUS_800 */
    "Laser Enhanced Turbo VGA: 800x600 16-color"	/* VD_LASER_800 */
};
const word svgaNumDevices = sizeof(svgaDeviceNames) / sizeof(svgaDeviceNames[0]);

const DriverDeviceTable DriverDevices = {
    sizeof(svgaDeviceNames) / sizeof(svgaDeviceNames[0]), svgaDeviceNames,
    NULL, 0
};
