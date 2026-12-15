##############################################################################
#
# pnglib32.gp -- the PNG library (pnglib.lib) in C (Port32/ABI.md): the
# parameters of pnglib.gp for gpgeode.  The 16-bit build keeps pnglib.gp,
# whose entries are the Pascal names; here they have the C names, in the
# order of pnglib.gp.
#
##############################################################################
name pnglib.lib
longname "PNG Library"
tokenchars "PNGL"
tokenid 0
type	library, single

library	geos
library	ansic
library	zlib
library	extgraph

export pngImportConvertFile
export pngImportCheckHeader
export pngImportProcessChunks
export pngImportWhatOutputFormat
export pngImportInitiateOutputBitmap
export pngImportHandlePalette
export pngImportInitIDATProcessingState
export pngImportGetNextIDATScanline
export pngImportIDATProcessingUnlockHandles
export pngImportApplyGEOSFormatTransformations
export pngImportWriteScanlineToBitmap
export pngImportIDATProcessingLockHandles
export pngImportCleanupIDATProcessingState
export pngCalcBytesPerRow
export pngCalcBytesPerPixel
export pngCalcLineAllocSize
skip 1
export pngConvert16BitLineTo8Bit
export pngPad1BitTo4Bit
export pngPad2BitTo4Bit
incminor
export pngAlphaChannelBlend
export pngAlphaChannelToMask
export pngExportBitmapFHandle
