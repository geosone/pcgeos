##############################################################################
#
# xjpeg32.gp -- the XJpeg translation library (xjpeg.lib, Breadbox) in C
# (Port32/ABI.md): the parameters of xjpeg.gp for gpgeode.  The 16-bit
# build keeps xjpeg.gp.  The entries are those of xjpeg.gp (the
# TransRoutine numbers of xlatLib.h), then the library's format table,
# which impex finds by name.  The decoder is the fast one (fjpeg).
#
##############################################################################
name xjpeg.lib
longname "XJpeg Translator"
tokenchars "TLGR"
tokenid 0
type	library, single

entry	TransLibraryEntry

library	geos
library	ui
library	ansic
library	impex
library	fjpeg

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
