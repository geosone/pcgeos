/*
 * vidcomUtils.c -- after vidcomUtils.asm (SetDither and RotateDither
 * for the VGAlike 4-bit drivers) and the CheckSetDither macro of
 * vidcomMacro.def: the color a palette device draws a span in.
 *
 * The asm kept one ditherMatrix in the driver's variables and rebuilt
 * it when the color or the pattern position changed; here the caller
 * keeps a VidColorState for the span it draws.  RotateDither turned the
 * matrix by the window's pattern position; VidColor4At looks the pixel
 * up with that offset instead, which picks the same bit.
 *
 * VidMapRGB is the kernel's MapRGBtoIndex on the driver's palette, for
 * what comes without an index (bitmaps' pixels, save under, inverting).
 */
#include "vidcom.h"

extern const byte vidColorDither[17 * 4];	/* vidcomDither.c */

/* GrCalcLuminance (CalcLuminance of the kernel), bit for bit */
static byte Luminance(byte r, byte g, byte b)
{
    byte l = (byte) ((r >> 2) + (r >> 4) + (g >> 1) + (g >> 4) + (b >> 3));
    byte c = (byte) (((r >> 3) & 1) + ((g >> 3) & 1) + ((b >> 2) & 1));

    return (byte) (l + (c >> 1) + (c & 1));
}

/* a component / 16, rounded (shr 4, adc 0): 0 to 16 */
#define LEVEL(v)	((byte) (((v) >> 4) + (((v) >> 3) & 1)))

byte VidMapRGB(dword c, byte last)
{
    byte r = (byte) (c >> 16), g = (byte) (c >> 8), b = (byte) c;
    word best = 0xffff, d, dr, dg, db, m;
    word i;
    byte index = 0;

    for (i = 0; i <= last; i++) {
	const RGBValue *e = &vidPalette[i];

	dr = (word) (e->RGB_red > r ? e->RGB_red - r : r - e->RGB_red);
	dg = (word) (e->RGB_green > g ? e->RGB_green - g : g - e->RGB_green);
	db = (word) (e->RGB_blue > b ? e->RGB_blue - b : b - e->RGB_blue);
	m = dr;
	if (dg >= m)
	    m = dg;
	if (db >= m)
	    m = db;
	d = (word) (dr + dg + db + m);
	if (d < best) {
	    best = d;
	    index = (byte) i;
	    if (!d)
		break;
	}
    }
    return index;
}

/*
 * CheckSetDither for a VGAlike 4-bit driver (IS_CLR4, not BIT_CLR4):
 * the attributes' index unless they ask for dithering (CMT_DITHER), the
 * mix mode takes the source, and the color is not one of the 16 (no
 * AO_USE_INDEX, or an index of 16 or more); then SetDither's four
 * planes: blue, green, red from the components, the highlight from the
 * luminance.
 */
void VidColor4(const VidDrawState *ds, VidColorState *c)
{
    byte r, g, b, l, p;
    const byte *t[4];

    c->VCS_dither = FALSE;
    if (ds->VDS_index == VID_NO_INDEX) {
	c->VCS_index = VidMapRGB(ds->VDS_color, 15);
	return;
    }
    c->VCS_index = (byte) (ds->VDS_index & 0x0f);
    if (!(ds->VDS_map & CMM_MAP_TYPE) || !(ds->VDS_mix & 1))
	return;
    if ((ds->VDS_flags & AO_USE_INDEX) && !(ds->VDS_index & 0xf0))
	return;
    c->VCS_dither = TRUE;
    r = (byte) (ds->VDS_color >> 16);
    g = (byte) (ds->VDS_color >> 8);
    b = (byte) ds->VDS_color;
    l = Luminance(r, g, b);
    t[0] = &vidColorDither[LEVEL(b) * 4];
    t[1] = &vidColorDither[LEVEL(g) * 4];
    t[2] = &vidColorDither[LEVEL(r) * 4];
    t[3] = &vidColorDither[LEVEL(l) * 4];
    for (p = 0; p < 4; p++)
	memcpy(&c->VCS_matrix[p * 4], t[p], 4);
    c->VCS_rotX = (byte) (ds->VDS_pattPos & 7);
    c->VCS_rotY = (byte) ((ds->VDS_pattPos >> 8) & 3);
}

/* the index at x, y: RotateDither turned each plane's bytes right by
 * the x position and its lines down by the y position */
byte VidColor4At(const VidColorState *c, sword x, sword y)
{
    byte i = 0, p, line, bit;

    if (!c->VCS_dither)
	return c->VCS_index;
    line = (byte) ((y - c->VCS_rotY) & 3);
    bit = (byte) (0x80 >> ((x - c->VCS_rotX) & 7));
    for (p = 0; p < 4; p++)
	if (c->VCS_matrix[p * 4 + line] & bit)
	    i = (byte) (i | (1 << p));
    return i;
}
