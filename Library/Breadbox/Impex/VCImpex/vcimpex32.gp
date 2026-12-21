##############################################################################
#
# vcimpex32.gp -- the V-Convert CGM/HPGL translation library (vcimpex.lib)
# in C (Port32/ABI.md): the parameters of vcimpex.gp for gpgeode.  The 16-bit
# build keeps vcimpex.gp.  The entries are those of the other translators
# (the TransRoutine numbers of xlatLib.h), then the library's format table,
# which impex finds by name.  On the meta layer (meta.lib).
#
##############################################################################
name vcimpex.lib
longname "VConvert CGM/HPGL Translator"
tokenchars "TLGR"
tokenid 0
type	library, single

entry	VCLibraryEntry

library	geos
library	ui
library	ansic
library	math
library	impex
library	meta

resource Interface ui-object read-only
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
