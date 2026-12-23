##############################################################################
#
# dbase3_32.gp -- the dBase III translation library (dbase3.geo) in C, beside the asm
# (dbase3.gp for the 16-bit build).  The entries keep the numbers of dbase3.gp
# (the TransRoutine numbers, TR_* of xlatLib.h); the variable
# TransLibraryHeader (Lib/libFormat.goc) follows, which impex finds by name
# (xlatLib.h, Port32).  The code resources of the asm are host code.
#
##############################################################################
name dbase3.lib
longname "dBase III Translator"
tokenchars "TLSS"
tokenid 0
type	library, single
entry	TransLibraryEntry
library	geos
library	ui
library	impex
library	ssmeta
library	math
library	ansic
resource FormatStrings	lmem shared read-only
resource Strings	lmem shared read-only
resource ImportUI	ui-object read-only
resource ExportUI	ui-object read-only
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
export	ImpexMappingControlClass
