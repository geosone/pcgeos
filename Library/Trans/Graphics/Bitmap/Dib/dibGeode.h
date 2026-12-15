/*
 * dibGeode.h -- after dibGeode.def and dibConstant.def: what the files
 * of the Dib library (dib.geo) share.
 */
#ifndef __DIBGEODE_H
#define __DIBGEODE_H

#include <geos.h>
#include <geode.h>
#include <library.h>
#include <resource.h>
#include <ec.h>
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <hugearr.h>
#include <graphics.h>
#include <gstring.h>
#include <geoworks.h>
#include <xlatLib.h>
#include <Internal/videoDr.h>
#include <Internal/dib.h>

/* the buffer size of the import callback of GrDrawBitmap (5K) and the
 * size of the temporary bitmap of the export (50K) */
#define DIB_IMPORT_BUFF_SIZE	0x1400
#define DIB_EXPORT_BUFF_SIZE	0xc800

/* DIB biBitCount values */
#define DIB_MONO	1
#define DIB_4BIT	4
#define DIB_8BIT	8
#define DIB_24BIT	24

#define NO_COMPRESS	0

/*
 * A DIB file starts with a DIBFileHeader and a DIBBitmapInfo, both
 * little-endian, in 14 and 40 bytes with no padding.  The structures
 * are not read as they are (they would take the padding of the host):
 * DIBHeaders is what DibParseHeaders makes of the bytes, and
 * DibPutHeaders makes the bytes of it.
 */
#define DIB_FILE_HEADER_SIZE	14
#define DIB_BITMAP_INFO_SIZE	40
#define DIB_HEADERS_SIZE	(DIB_FILE_HEADER_SIZE + DIB_BITMAP_INFO_SIZE)

typedef struct {
    word	DBFH_type;	/* must be BITMAP_TYPE_DIB */
    dword	DBFH_size;	/* size of the file */
    dword	DBFH_reserved;
    dword	DBFH_offBit;	/* offset to the bitmap */
} DIBFileHeader;

typedef struct {
    dword	DBI_size;	/* size of the info header */
    dword	DBI_width;
    dword	DBI_height;
    word	DBI_planes;	/* must be 1 */
    word	DBI_bitCnt;	/* bits per pixel */
    dword	DBI_compress;
    dword	DBI_iSize;	/* size of the image */
    dword	DBI_xRes;	/* pixels per meter */
    dword	DBI_yRes;
    dword	DBI_colorUsed;	/* number of colors used, 0: all */
    dword	DBI_colorImp;
} DIBBitmapInfo;

typedef struct {
    DIBFileHeader	DB_fileHeader;
    DIBBitmapInfo	DB_info;
} DIBBitmapHeader;

extern void DibParseHeaders(const byte *buf, DIBBitmapHeader *hdr);
extern void DibPutHeaders(byte *buf, const DIBBitmapHeader *hdr);


/* importDIB.goc, exportDIB.goc: the file is open at the start, the
 * transfer item is in xferFile */
extern TransError DibImport(FileHandle dib, VMFileHandle xferFile,
			    VMChain *xferFormat, MemHandle *customMsg);
extern TransError DibExport(FileHandle dib, VMFileHandle xferFile,
			    VMChain xferChain, const ExportMetaInfo *info,
			    MemHandle *customMsg);

#endif /* __DIBGEODE_H */
