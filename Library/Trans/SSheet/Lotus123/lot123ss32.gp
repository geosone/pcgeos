##############################################################################
#
# lot123ss32.gp -- the Lotus 1-2-3 translation library (lot123ss.geo) in C,
# beside the asm (lot123ss.gp for the 16-bit build).  The entries keep the
# numbers of lot123ss.gp (the TransRoutine numbers, TR_* of xlatLib.h); the
# variable TransLibraryHeader (Lib/libFormat.goc) follows, which impex finds
# by name (xlatLib.h, Port32).  The code resources of the asm are host code.
#
##############################################################################
name lot123ss.lib
longname "Lotus 123 Translator"
tokenchars "TLSS"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	ansic
library	impex
library	math
library	ssmeta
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
