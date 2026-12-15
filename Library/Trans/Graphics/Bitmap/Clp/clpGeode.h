/*
 * clpGeode.h -- after clpGeode.def, clp.def and clpGlobal.def: what the
 * files of the Clp translation library (clp.geo) share.
 */
#ifndef __CLPGEODE_H
#define __CLPGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the format number of the library's one format (GF_CLP_B) */
#define GF_CLP_B	0

/* the export options (CLPExportBlock): the bits per pixel (1, 4 or 8;
 * the default is monochrome) */
typedef struct {
    byte	CEO_bitCount;
} CLPExportBlock;

/* the conversion code of Halcyon Software */
extern short ImportClp(FILE *, FILE *);
extern short ExportClp(FILE *dibfile, FILE *clpfile);

#endif /* __CLPGEODE_H */
