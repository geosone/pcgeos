/* hugebm.h -- where the fields of a huge bitmap's header are in its
 * directory block (bmp.c, pal.c) */
#ifndef __HUGEBM_H
#define __HUGEBM_H
#include <hugearr.h>

/* the header of a huge bitmap: its HugeArrayDirectory, then its CBitmap
 * (the 16-bit offsets; Port32 has a bigger directory) */
#ifdef GEOS_PORT32
#include <stddef.h>
#define HB_BITMAP	((word) sizeof(HugeArrayDirectory))
#define HB_FIELD(f)	((word) (HB_BITMAP + offsetof(CBitmap, f)))
#define HB_WIDTH	HB_FIELD(CB_simple.B_width)
#define HB_HEIGHT	HB_FIELD(CB_simple.B_height)
#define HB_COMPACT	HB_FIELD(CB_simple.B_compact)
#define HB_TYPE		HB_FIELD(CB_simple.B_type)
#define HB_PALETTE	HB_FIELD(CB_palette)
#else
#define HB_BITMAP	0x1a
#define HB_WIDTH	0x1a
#define HB_HEIGHT	0x1c
#define HB_COMPACT	0x1e
#define HB_TYPE		0x1f
#define HB_PALETTE	0x28
#endif
#endif
