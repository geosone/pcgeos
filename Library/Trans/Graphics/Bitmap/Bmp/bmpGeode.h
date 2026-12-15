/*
 * bmpGeode.h -- after bmpGeode.def, bmp.def and bmpGlobal.def: what
 * the files of the Bmp translation library (bmp.geo) share.
 */
#ifndef __BMPGEODE_H
#define __BMPGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the export options (BMPExportBlock): the bits per pixel (1, 4, 8 or 24;
 * the default is monochrome) and the format to export to */
typedef struct {
    byte	BEO_bitCount;
    word	BEO_format;
} BMPExportBlock;

/* BmpFormatType, the identifiers of the format items */
#define BMP_WIN20	5		/* Windows 2.x Device Dependent Bitmap */
#define BMP_WIN30	6		/* Windows 3.0 DIB: the default */
#define BMP_PM10	7		/* OS/2 DIB */
#define BMP_RLE30	9		/* Windows 3.0 DIB, compressed (RLE) */

/* the format number of the library's one format (GF_BMP_B) */
#define GF_BMP_B	0

/* the conversion code of Halcyon Software (ImportC/bmp2dib.c,
 * ExportC/dib2bmp.c) */
extern short ImportBmp(FILE *bmpfile, FILE *dibfile);
extern short ExportBmp(FILE *dibfile, FILE *bmpfile, short formatOption);

#endif /* __BMPGEODE_H */
