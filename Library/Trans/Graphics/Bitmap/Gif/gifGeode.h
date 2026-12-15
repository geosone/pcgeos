/*
 * gifGeode.h -- after gifGeode.def, gif.def and gifGlobal.def: what the
 * files of the Gif translation library (gif.geo) share.
 */
#ifndef __GIFGEODE_H
#define __GIFGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the format number of the library's one format (GF_GIF_B) */
#define GF_GIF_B	0

/* the export options (GIFExportBlock): the bits per pixel (1, 4 or 8;
 * the default is monochrome) */
typedef struct {
    byte	GEO_bitCount;
} GIFExportBlock;

/* the conversion code of Halcyon Software */
extern short ImportGif(FILE *, FILE *);
extern short ExportGif(FILE *dibfile, FILE *giffile);

#endif /* __GIFGEODE_H */
