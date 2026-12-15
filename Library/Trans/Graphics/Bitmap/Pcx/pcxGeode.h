/*
 * pcxGeode.h -- after pcxGeode.def, pcx.def and pcxGlobal.def: what the
 * files of the Pcx translation library (pcx.geo) share.
 */
#ifndef __PCXGEODE_H
#define __PCXGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the format number of the library's one format (GF_PCX_B) */
#define GF_PCX_B	0

/* the export options (PCXExportBlock): the bits per pixel (1, 4 or 8;
 * the default is monochrome) */
typedef struct {
    byte	PEO_bitCount;
} PCXExportBlock;

/* the conversion code of Halcyon Software */
extern short ImportPcx(FILE *, FILE *);
extern short ExportPcx(FILE *dibfile, FILE *pcxfile);

#endif /* __PCXGEODE_H */
