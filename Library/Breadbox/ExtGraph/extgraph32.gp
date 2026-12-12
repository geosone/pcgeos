#
# The extended graphics library (extgraph.lib, Breadbox) in C on Port32;
# the 16-bit build keeps extgraph.gp.  The entries are in the order of
# extgraph.gp.  The asm thunk of extgraph.gp (MY_GRPARSEGSTRING,
# ASMTOOLS/asmtoolsManager.asm) is C in PAL/pal.c: GrParseGString takes
# the element only, the gstate and the palette block go beside it.
#
name extgraph.lib

longname "Extended Graphics Lib"
tokenchars "ExGr"
tokenid    16431

type library, single

library geos
library ansic

export PalParseGString
export PalQuantPalette
export BmpGetBitmapSize
export BmpFillBitmapMosaic
export BmpGetBitmapType
export BmpGetBitmapPalette
export BmpGStringToBitmap
export ExtGrFillMosaic
export ExtGrGetGStringSize
export ExtGrDrawGString
export BmpSetBitmapPalette
export BmpSetBitmapPaletteEntry
export BmpRotate90
export BmpRotate180
export BmpRotate270
export BmpFlipVertical
export BmpFlipHorizontal
export BmpGetBitmapCompact
