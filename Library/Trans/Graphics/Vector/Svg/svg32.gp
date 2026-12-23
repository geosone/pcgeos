##############################################################################
#
# svg32.gp -- the SVG translation library (svg.lib) in C (Port32/ABI.md):
# the parameters of svg.gp for gpgeode.  The 16-bit build keeps svg.gp.
# The entries are the TransRoutine numbers (TR_*, xlatLib.h); the variable
# TransLibraryHeader (svgManager.goc) follows, which impex finds by
# name.  The converter is svglib.
#
##############################################################################
name svg.lib
longname "SVG Translator"
tokenchars "TLGR"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ansic
library	impex
library	svglib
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
