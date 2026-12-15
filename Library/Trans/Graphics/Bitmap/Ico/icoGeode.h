/*
 * icoGeode.h -- after icoGeode.def, ico.def and icoGlobal.def: what the
 * files of the Ico translation library (ico.geo) share.
 */
#ifndef __ICOGEODE_H
#define __ICOGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <heap.h>
#include <file.h>
#include <xlatLib.h>
#include "graphicsCommon.h"

/* the format number of the library's one format (GF_ICO_B) */
#define GF_ICO_B	0

/* the export options (ICOExportBlock): the bits per pixel (1 or 4; the
 * default is monochrome) and the format */
typedef struct {
    byte	IEO_bitCount;
    word	IEO_format;
} ICOExportBlock;

/* IcoFormatType */
#define ICO_WIN30	6		/* Windows 3.0 DIB: the default */
#define ICO_PM10	7		/* OS/2 DIB */

/* the conversion code of Halcyon Software */
extern short ImportIco(FILE *, FILE *);
extern short ExportIco(FILE *dibfile, FILE *icofile, short option);

#endif /* __ICOGEODE_H */
