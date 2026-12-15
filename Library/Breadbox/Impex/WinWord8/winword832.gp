##############################################################################
#
# winword832.gp -- the parameters of winword8.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps winword8.gp.
#
##############################################################################
name winword8.lib
longname "Word 8 Translator"
tokenchars "TLTX"
tokenid 16431
type    library, single
entry   TransLibraryEntry
library	geos
library ui
library impex
library ansic
library text
library sstor
library wfwlib
resource FormatStrings			lmem shared read-only

export TransGetImportUI
export TransGetExportUI
export TransInitImportUI
export TransInitExportUI
export TransGetImportOptions
export TransGetExportOptions
export TransImport
export TransExport
export TransGetFormat
export TransLibraryHeader
