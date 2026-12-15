##############################################################################
#
# bmptools32.gp -- the parameters of bmptools.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of bmptools.gp.  The 16-bit build keeps bmptools.gp.
#
##############################################################################

name            bmptools.lib
longname        "RabeSoft Bitmap Tool Library"
tokenchars      "BmpT"
tokenid         16480

type            library, single


library         geos
library         ansic
library         ui


resource DataResource      lmem read-only shared
resource PaletteResource   lmem read-only shared

usernotes	"International version 1.1.0"





export	BTCreateOffscreenBitmap
export	BTSetBitmapHeight
export	BTGetMoreBitmapInfos
export	BTBitmapToolLockHeader
export	BTGetBitmapPalette
export	BTSetBitmapPalette

export	BTBitmapLock
export	BTBitmapUnlock
export	BTBitmapRelock
export	BTBitmapNext
export	BTBitmapPrev

export	BTClipBitmap
export	BTInflateBitmap
export	BTCopyBitmap
export	BTFlipBitmap

export	BTCreateThumbnailMakerStruct


export	DragCreateDragGState
export	DragDestroyDragGState

export	DragPrepareForDragMode
export	DragEnterDragMode
export	DragHandleMouseMove
export	DragLeaveDragMode

export	DragDrawDragRect
export	DragGetDragBounds
export	DragSetBitmapSize

export	PictureDisplayClass

export	BTCopyBitmapToClipboard
export	BTCopyGStringToClipboard
export	BTTestClipboardItem
export	BTGetClipboardItem

export	BTDrawBitmapWithMasks
export	BTDrawGString
export	BTLoadAndDrawGString

incminor
export	BTSetDebugText
export	BTFlipBitmapV
export	BTFlipBitmapH
export	BTRotateBitmap180
export	BTRotateBitmap90
export	BTRotateBitmap270

export	BTExtractTransparencyMask
export	BTApplyTransparencyMask
export	BTCopyToBitmapWithMask
export	BTApplyTransparencyColor
export	BTCopyBitmapAndRemoveMask
export	BTBitmapFillMask

export	BTSetColorForMaskedPixels
export	BTLockGEOSStandardPalette
export	BTUnlockGEOSStandardPalette
export	BTApproxRGBPaletteLinear

export	BTCreatePaletteByMedianCut
export	BTDitherByFloydSteinberg
export	BTConvertBitmapColorsByReplace
export	BTShiftImage
export	BTScaleBitmapSystem
export	BTScaleBitmapBilinear


