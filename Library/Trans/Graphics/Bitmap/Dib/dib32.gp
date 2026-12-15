##############################################################################
#
# dib32.gp -- the bitmap metafile library (dib.lib) in C (Port32/ABI.md):
# the parameters of dib.gp for gpgeode.  The 16-bit build keeps dib.gp.
# The entries are those of dib.gp (IMPORT_CONVERT_TO_TRANSFER_ITEM and
# EXPORT_CONVERT_TO_DIB_METAFILE of Internal/dib.h), which impex calls
# through ImpexImportFromMetafile and ImpexExportToMetafile.  The library
# has no entry routine (the asm's neither) and no string resource: the
# error text of the 24-bit import is in importDIB.goc.
#
##############################################################################
name dib.lib
longname "Bitmap Metafile Converter"
tokenchars "TLD0"
tokenid 0
type	library, single

library	geos
library	ui
library	ansic
library impex

nosort

export ImpexImportGraphicsConvertToTransferItem
export ImpexExportGraphicsConvertToDIBMetafile
