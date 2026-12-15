/*
 * tifGeode.h -- after tifGeode.def, tif.def and tifGlobal.def: what the
 * files of the Tif translation library (tif.geo) share.
 */
#ifndef __TIFGEODE_H
#define __TIFGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the format number of the library's one format (GF_TIF_B) */
#define GF_TIF_B	0

/* the export options (TIFExportBlock): the bits per pixel (1, 4 or 8; the
 * default is monochrome) and the compression */
typedef struct {
    byte	TEO_bitCount;
    word	TEO_compress;
} TIFExportBlock;

/* TifComprType */
#define TIF_NOCOMP	0
#define TIF_PACKBIT	1
#define TIF_LZW		2
#define TIF_CCITT	3
#define TIF_AUTOCMPR	4	/* monochrome: PackBits, else LZW */

#define TIFF_VERSION		0x2a
#define TIFF_BYTE_ORDER_INTEL	0x4949
#define TIFF_BYTE_ORDER_MOTOR	0x4d4d

/* the conversion code of Halcyon Software */
extern short ImportTif(FILE *, FILE *);
extern short ExportTif(FILE *dibfile, FILE *tiffile, short option);

#endif /* __TIFGEODE_H */
