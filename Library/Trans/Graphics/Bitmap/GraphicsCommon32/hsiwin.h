/*
 * hsiwin.h -- the part of Halcyon Software's Windows header
 * (GraphicsCommonH/hsiwin.h) that the conversion code uses, for Port32:
 * the macros and the DIB structures, with the packing of the 16-bit
 * build (2 bytes) so that BITMAPFILEHEADER has its 14 bytes.
 */
#ifndef __HSIWIN32_H
#define __HSIWIN32_H

#include "hsiport.h"

#ifndef max
#define max(a,b)	(((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a,b)	(((a) < (b)) ? (a) : (b))
#endif

#define MAKELONG(a,b)   ((LONG)(((WORD)(a)) | ((DWORD)((WORD)(b))) << 16))
#define MAKEWORD(a,b)   ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#define LOWORD(l)                ((WORD)(l))
#define HIWORD(l)                ((WORD)(((DWORD)(l) >> 16) & 0xFFFF))
#define LOBYTE(w)                ((BYTE)(w))
#define HIBYTE(w)                ((BYTE)(((WORD)(w) >> 8) & 0xFF))
typedef dword                   HANDLE;
typedef HANDLE             HWND;
typedef HANDLE             GLOBALHANDLE;
typedef HANDLE             LOCALHANDLE;

typedef struct tagRECT
   {
   SHORT         left;
   SHORT         top;
   SHORT         right;
   SHORT         bottom;
   } RECT;
 
typedef RECT                    *PRECT;
typedef RECT             *NPRECT;
typedef RECT            *LPRECT;
 
typedef struct tagPOINT
   {
   SHORT         x;
   SHORT         y;
   } POINT;
 
typedef POINT                    *PPOINT;
typedef POINT             *NPPOINT;
#pragma pack(push, 2)
/* Bitmap Header Definition */
typedef struct tagBITMAP
   {
   SHORT         bmType;
   SHORT         bmWidth;
   SHORT         bmHeight;
   SHORT         bmWidthBytes;
   BYTE        bmPlanes;
   BYTE        bmBitsPixel;
   LPSTR        bmBits;
   } BITMAP;
 
typedef BITMAP                    *PBITMAP;
typedef BITMAP         *NPBITMAP;
typedef BITMAP            *LPBITMAP;
 
typedef struct tagRGBTRIPLE 
   {
        BYTE        rgbtBlue;
        BYTE        rgbtGreen;
        BYTE        rgbtRed;
   } RGBTRIPLE;
 
typedef struct tagRGBQUAD 
   {
        BYTE        rgbBlue;
        BYTE        rgbGreen;
        BYTE        rgbRed;
        BYTE        rgbReserved;
   } RGBQUAD;
 
/* structures for defining DIBs */
typedef struct tagBITMAPCOREHEADER
   {
        DWORD        bcSize;                        /* used to get to color table */
        WORD        bcWidth;
        WORD        bcHeight;
        WORD        bcPlanes;
        WORD        bcBitCount;
   } BITMAPCOREHEADER;
typedef BITMAPCOREHEADER *LPBITMAPCOREHEADER;
typedef BITMAPCOREHEADER *PBITMAPCOREHEADER;
 
typedef struct tagBITMAPINFOHEADER
   {
          DWORD           biSize;
          DWORD           biWidth;
          DWORD           biHeight;
          WORD           biPlanes;
          WORD           biBitCount;
 
        DWORD           biCompression;
        DWORD           biSizeImage;
        DWORD           biXPelsPerMeter;
        DWORD           biYPelsPerMeter;
        DWORD           biClrUsed;
        DWORD           biClrImportant;
   } BITMAPINFOHEADER;
 
typedef BITMAPINFOHEADER *LPBITMAPINFOHEADER;
typedef BITMAPINFOHEADER *PBITMAPINFOHEADER;
 
/* constants for the biCompression field */
#define BI_RGB      0L
#define BI_RLE8     1L
#define BI_RLE4     2L
 
typedef struct tagBITMAPINFO
   { 
   BITMAPINFOHEADER        bmiHeader;
   RGBQUAD                bmiColors[1];
   } BITMAPINFO;
typedef BITMAPINFO *LPBITMAPINFO;
typedef BITMAPINFO *PBITMAPINFO;
 
typedef struct tagBITMAPCOREINFO
   { 
   BITMAPCOREHEADER        bmciHeader;
   RGBTRIPLE                   bmciColors[1];
   } BITMAPCOREINFO;
typedef BITMAPCOREINFO *LPBITMAPCOREINFO;
typedef BITMAPCOREINFO *PBITMAPCOREINFO;
 
typedef struct tagBITMAPFILEHEADER
   {
        WORD        bfType;
        DWORD        bfSize;
   WORD    bfReserved1;
   WORD    bfReserved2;
        DWORD        bfOffBits;
   } BITMAPFILEHEADER;
typedef BITMAPFILEHEADER *LPBITMAPFILEHEADER;

typedef struct tagPALETTEENTRY
   {
   BYTE        peRed;
   BYTE        peGreen;
   BYTE        peBlue;
   BYTE        peFlags;
   } PALETTEENTRY;
typedef PALETTEENTRY *LPPALETTEENTRY;
typedef BITMAPFILEHEADER     *PBITMAPFILEHEADER;
 
#pragma pack(pop)

#endif /* __HSIWIN32_H */
