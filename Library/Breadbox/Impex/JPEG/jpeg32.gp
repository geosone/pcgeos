##############################################################################
#
# jpeg32.gp -- the Jpeg translation library (jpeg.lib, Breadbox) in C
# (Port32/ABI.md): the parameters of jpeg.gp for gpgeode.  The 16-bit build
# keeps jpeg.gp.  The entries are those of jpeg.gp (the TransRoutine
# numbers of xlatLib.h), then the library's format table, which impex finds
# by name.  The libraries are those of jpeg.gp: the IJG library does the
# compression.
#
##############################################################################
name jpeg.lib
longname "Jpeg Translator"
tokenchars "TLGR"
tokenid 0
type	library, single

entry	TransLibraryEntry

library	geos
library	ui
library	ansic
library	impex
library	ijgjpeg

resource ExportInterface ui-object read-only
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
