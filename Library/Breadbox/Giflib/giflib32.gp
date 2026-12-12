#
# The GIF library (giflib.lib, Breadbox) in C on Port32; the 16-bit
# build keeps giflib.gp.  The entries are in the order of giflib.gp.
#
name giflib.lib
longname "Gif Library"

type library, single

tokenchars "GifL"
tokenid    16431

library geos
library ansic
library extgraph

export GifImportBitmapFName
export GifExportBitmapFName
export GifImportBitmapFHandle
export GifExportBitmapFHandle
export GifImportTestBitmapFName
export GifImportTestBitmapFHandle
export GifExportStreamCreate
export GifExportStreamWriteLine
export GifExportStreamDestroy
