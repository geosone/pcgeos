##############################################################################
#
# clp32.gp -- the Clp translation library (clp.lib) in C (Port32/ABI.md):
# the parameters of clp.gp for gpgeode.  The 16-bit build keeps clp.gp.
# The entries are the TransRoutine numbers (TR_*, xlatLib.h); the variable
# TransLibraryHeader (Lib/libFormat.goc) follows, which impex finds by
# name.  ExportUI is the options UI.
#
##############################################################################
name clp.lib
longname "Clp Translator"
tokenchars "TLGR"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	ansic
library	math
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
