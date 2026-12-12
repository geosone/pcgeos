/*
 * vga8Dither.c -- after vga8Dither.asm: the tables SetDither
 * (vga8Utils.c) builds an 8-bit dither matrix from.
 *
 * ditherBase and ditherMod are the asm's tables of a component divided
 * by 51 (the step of the 6x6x6 color cube, 0 to 5) and its remainder;
 * they are made here by those two divisions, which give the asm's 256
 * bytes each.
 */
#include "vga8.h"

#define B8(v)	(v) / 51, (v + 1) / 51, (v + 2) / 51, (v + 3) / 51, \
		(v + 4) / 51, (v + 5) / 51, (v + 6) / 51, (v + 7) / 51
#define M8(v)	(v) % 51, (v + 1) % 51, (v + 2) % 51, (v + 3) % 51, \
		(v + 4) % 51, (v + 5) % 51, (v + 6) % 51, (v + 7) % 51
#define B64(v)	B8(v), B8(v + 8), B8(v + 16), B8(v + 24), \
		B8(v + 32), B8(v + 40), B8(v + 48), B8(v + 56)
#define M64(v)	M8(v), M8(v + 8), M8(v + 16), M8(v + 24), \
		M8(v + 32), M8(v + 40), M8(v + 48), M8(v + 56)

const byte ditherBase[256] = { B64(0), B64(64), B64(128), B64(192) };
const byte ditherMod[256] = { M64(0), M64(64), M64(128), M64(192) };

/* the cube's first entry (0x28) and its steps */
const byte ditherRed[6] = { 0, 36, 72, 108, 144, 180 };
const byte ditherGreen[6] = { 0, 6, 12, 18, 24, 30 };
const byte ditherBlue[6] = { 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d };

/* an ordered dither of 4x4: the remainder above which a pixel takes the
 * next step */
const byte ditherCutoff[16] = {
    0x00, 0x1a, 0x06, 0x20,
    0x27, 0x0d, 0x2d, 0x13,
    0x09, 0x23, 0x03, 0x1d,
    0x30, 0x16, 0x2a, 0x10
};
