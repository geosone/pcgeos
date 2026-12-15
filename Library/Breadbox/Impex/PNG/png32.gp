##############################################################################
#
# png32.gp -- the PNG translation library (png.lib) in C (Port32/ABI.md):
# the parameters of png.gp for gpgeode.  The 16-bit build keeps png.gp.
#
##############################################################################
name png.lib
longname "PNG Translator"
tokenchars "TLGR"
tokenid 0
type	library, single

entry	TransLibraryEntry

library	geos
library	ui
library	ansic
library	impex
library	extgraph
library	color
library	pnglib

resource ExportInterface ui-object read-only
resource ImportInterface ui-object read-only
resource FormatStrings lmem shared read-only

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
