##############################################################################
#
# bmp32.gp -- the Bmp translation library (bmp.lib) in C (Port32/ABI.md):
# the parameters of bmp.gp for gpgeode.  The 16-bit build keeps bmp.gp.
# The entries are the TransRoutine numbers (TR_*, xlatLib.h); the variable
# TransLibraryHeader (Lib/libFormat.goc) follows, which impex finds by
# name.  The asm's code resources are host code here, ExportUI the
# options UI.
#
##############################################################################
name bmp.lib
longname "Bmp Translator"
tokenchars "TLGR"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	ansic
library	impex
library	dib
resource ExportUI	ui-object read-only
resource FormatStrings	lmem shared read-only
export	TransGetImportUI
export	TransGetExportUI
export	TransInitImportUI
export	TransInitExportUI
export	TransGetImportOptions
export	TransGetExportOptions
export	TransImport
export	TransExport
export	TransGetFormat
export	TransLibraryHeader
