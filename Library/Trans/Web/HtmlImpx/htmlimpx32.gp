##############################################################################
#
# htmlimpx32.gp -- the HTML translation library (htmlimpx.lib) in C
# (Port32/ABI.md): the parameters of htmlimpx.gp for gpgeode.  The 16-bit
# build keeps htmlimpx.gp.  The entries are the TransRoutine numbers (TR_*,
# xlatLib.h); the variable TransLibraryHeader (htmlimpt/htmlimptManager.goc)
# follows, which impex finds by name.  ImportInterface is the options UI of
# the import.
#
##############################################################################
name htmlimpx.lib
longname "HTML Translator"
tokenchars "TLTX"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	impex
library	text
library	ansic
library	html4par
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
