/*
 * hgcTables.c -- after hgcTables.asm: what VidSetHGC puts into the BIOS
 * data area (40:49h: the BIOS's view of the graphics mode) and the 6845
 * registers 0 to 9 of 720x348 graphics.  (vidTestRoutines and
 * vidSetRoutines are in hgcAdmin.c.)
 */
#include "hgc.h"

#define CRTC_ADDRESS	0x3b4

const byte hgcBIOSData[BIOS_DATA_LENGTH] = {
    7,				/* CRT Mode */
    80, 0,			/* CRT Columns */
    0x00, 0x80,			/* CRT Length */
    0, 0,			/* CRT Start */
    0, 0, 0, 0, 0, 0, 0, 0,	/* Cursor position */
    0, 0, 0, 0, 0, 0, 0, 0,
    0, 0,			/* Cursor mode */
    0,				/* Active Page */
    CRTC_ADDRESS & 0xff, CRTC_ADDRESS >> 8,	/* CRT Controller Address */
    0x0a,			/* CRT Mode Set */
    0				/* CRT Palette (unused) */
};

const byte hgcCRTCParams[CRTC_PARAMS_LENGTH] = {
    0x35,			/* CRTC_REG_HORIZ_TOTAL */
    0x2d,			/* CRTC_REG_HORIZ_DISPLAYED */
    0x2e,			/* CRTC_REG_HORIZ_SYNC_POS */
    0x07,			/* CRTC_REG_HORIZ_SYNC_WIDTH */
    0x5b,			/* CRTC_REG_VERT_TOTAL */
    0x02,			/* CRTC_REG_VERT_ADJUST */
    0x57,			/* CRTC_REG_VERT_DISPLAYED */
    0x57,			/* CRTC_REG_VERT_SYNC_POS */
    0x02,			/* CRTC_REG_INTERLACE_MODE */
    0x03			/* CRTC_REG_MAX_SCAN_LINE */
};
