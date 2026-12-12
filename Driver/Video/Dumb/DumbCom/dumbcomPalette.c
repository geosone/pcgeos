/*
 * dumbcomPalette.c -- after dumbcomPalette.asm: the two entries of the
 * monochrome drivers' palette (currentPalette: 0 white, 1 black) and
 * SetDevicePalette, which does nothing: the screen has no palette.
 *
 * VidSetPalette and VidGetPalette of vidcomPalette.asm with
 * NUM_PAL_ENTRIES 2: what is set goes into the two entries (no more),
 * what is asked for comes from them (no more than two); through the C
 * vidcom's palette hook (vidDevPalette, set by DumbOpen).
 */
#include "dumbcom.h"

#define NUM_PAL_ENTRIES	2

static RGBValue currentPalette[NUM_PAL_ENTRIES] = {
    { 0xff, 0xff, 0xff },		/* entry 0 -- white */
    { 0x00, 0x00, 0x00 }		/* entry 1 -- black */
};

/* dx:si the RGBValues, al the first entry, cx the count */
Boolean DumbPalette(DriverRegs *r, Boolean set)
{
    RGBValue *p = r->DR_dsSi;
    word first = (byte) r->DR_ax, n = (word) r->DR_cx;

    if (!p)
	return TRUE;
    if (set) {
	if (first + n > NUM_PAL_ENTRIES)
	    n = first < NUM_PAL_ENTRIES ? (word) (NUM_PAL_ENTRIES - first) : 0;
	if (n)
	    memcpy(&currentPalette[first], p, n * sizeof(RGBValue));
	return TRUE;			/* SetDevicePalette: nothing */
    }
    /* as the asm: the count limited, not the first entry */
    if (n > NUM_PAL_ENTRIES)
	n = NUM_PAL_ENTRIES;
    if (first >= NUM_PAL_ENTRIES)
	n = 0;
    else if (first + n > NUM_PAL_ENTRIES)
	n = (word) (NUM_PAL_ENTRIES - first);
    memcpy(p, &currentPalette[first], n * sizeof(RGBValue));
    return TRUE;
}
