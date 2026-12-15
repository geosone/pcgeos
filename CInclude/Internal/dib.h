/*
 * dib.h -- after Include/Internal/dib.def: the bitmap metafile library
 * (dib.geo, Library/Trans/Graphics/Bitmap/Dib).  The bitmap translation
 * libraries (bmp, pcx, ...) turn their format into a DIB file and the
 * Dib library makes the transfer item of it, and the other way round;
 * impex calls its two routines through ImpexImportFromMetafile and
 * ImpexExportToMetafile with the entry numbers below.
 *
 * Port32: the routines are those of MetafileImportRoutine and
 * MetafileExportRoutine (xlatLib.h); the data of the export is the
 * ExportMetaInfo.
 */
#ifndef __INTERNAL_DIB_H
#define __INTERNAL_DIB_H

#include <geos.h>
#include <geode.h>
#include <geoworks.h>

/* the file header of a DIB file is "BM" */
#define BITMAP_TYPE_DIB		0x4d42

/* the entries of dib.lib (dib32.gp) */
#define IMPORT_CONVERT_TO_TRANSFER_ITEM	0
#define EXPORT_CONVERT_TO_DIB_METAFILE	1

/* ImpexExportGraphicsConvertToDIBMetafile: what the caller says of the
 * export (the data of ImpexExportToMetafile) */
typedef struct {
    word	EMI_bitCount;		/* 1, 4, 8 or 24 */
    word	EMI_clipboardFormat;	/* CIF_BITMAP or CIF_GRAPHICS_STRING */
    word	EMI_manufacturerID;	/* MANUFACTURER_ID_GEOWORKS */
} ExportMetaInfo;

#endif /* __INTERNAL_DIB_H */
