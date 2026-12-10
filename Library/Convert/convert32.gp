#
# The 1.X document conversion library (convert.geo) in C, beside the
# asm (convert.gp for the 16-bit build).  Callers take the entries by
# their numbers (CInclude/Internal/convert.goh), so they keep the order
# of convert.gp.  The text library, whose routines convertText calls
# (TextAllocClipboardObject, TextMapDefaultCharAttr ...), is imported
# here by name.
#
name convert.lib
type library, single

tokenchars "CVRT"
tokenid 0

longname "1.X Document Converter"

library geos
library ui
library grobj
library text

export ConvertVMFile
export ConvertDrawDocument
export ConvertGString
export ConvertGetVMBlockList
export ConvertDeleteViaBlockList
export ConvertOldGeoWriteDocument
export ConvertOldTextObject
export ConvertOldTextTransfer
export ConvertOldScrapbookDocument
export ConvertOldGeoDexDocument
