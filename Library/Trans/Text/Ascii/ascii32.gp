##############################################################################
#
# ascii32.gp -- the Ascii translation library (ascii.geo) in C, beside
# the asm (ascii.gp for the 16-bit build).  The entries keep the numbers
# of ascii.gp (the TransRoutine numbers, TR_* of xlatLib.h); the
# variable TransLibraryHeader (Lib/libFormat.goc) follows, which impex
# finds by name (xlatLib.h, Port32).  The code resources of the asm
# (ResidentCode, ExportCode, ImportCode, TransCommonCode) are host code.
#
##############################################################################
name ascii.lib
longname "Ascii Translator"
tokenchars "TLTX"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	text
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
