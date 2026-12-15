/*
 * graphicsCommon.h -- after graphicsGeode.def: what the bitmap
 * translation libraries (bmp, pcx, ico, clp, tif, gif) share, Port32:
 * the import of their format into a DIB file and the export of a DIB
 * file into it by the conversion code (Halcyon Software's C, in the
 * library's own files), the DIB file made and read by the Dib library
 * (dib.geo).
 */
#ifndef __GRAPHICSCOMMON_H
#define __GRAPHICSCOMMON_H

#include <geos.h>
#include <geode.h>
#include <geoworks.h>
#include <file.h>
#include <vm.h>
#include <heap.h>
#include <Ansi/stdio.h>
#include <xlatLib.h>
#include <Internal/dib.h>
#include "transCommonGlobal.h"

/* the conversion routines of a library: the file of the format into a DIB
 * stream, and a DIB stream into the file of the format (opt: what the
 * library's GraphicsGetExportOptions gave besides the bit count) */
typedef short GraphicsImportRoutine(FILE *source, FILE *dib);
typedef short GraphicsExportRoutine(FILE *dib, FILE *dest, short opt);

/* importCommon.c (ImportCode): the source file into a bitmap transfer
 * item by the routine; the result gets the chain, the manufacturer and
 * CIF_BITMAP, or the error and its text */
TransError GraphicsImportCommon(const ImportFrame *frame,
				GraphicsImportRoutine *routine,
				TransImportResult *result);

/* exportCommon.c (ExportCode): the transfer item into the output file
 * as a bitmap of bitCount bits (1, 4, 8 or 24) by the routine, which
 * gets opt */
TransError GraphicsExportCommon(const ExportFrame *frame, word bitCount,
				short opt, GraphicsExportRoutine *routine,
				MemHandle *customMsg);

#endif /* __GRAPHICSCOMMON_H */
