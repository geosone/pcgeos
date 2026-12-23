##############################################################################
#
# webp32.gp -- the WebP translation library (webp.lib) in C (Port32/ABI.md):
# the parameters of webp.gp for gpgeode.  The 16-bit build keeps webp.gp.
# The entries are the TransRoutine numbers (TR_*, xlatLib.h); the variable
# TransLibraryHeader (API/apiManager.goc) follows, which impex finds by
# name.  The decoder is webplib.
#
##############################################################################
name webp.lib
longname "WebP Translator"
tokenchars "TLGR"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ansic
library	impex
library	webplib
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
