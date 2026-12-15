##############################################################################
#
# bbgif32.gp -- the Breadbox GIF translation library (gif.lib there, bbgif.geo here) in C
# (Port32/ABI.md): the parameters of gif.gp for gpgeode.  The 16-bit
# build keeps gif.gp.  The entries are those of xjpeg.gp (the
# TransRoutine numbers of xlatLib.h), then the library's format table,
# which impex finds by name.  On the GIF library (giflib).
#
##############################################################################
name bbgif.lib
longname "Gif Translator"
tokenchars "TLGR"
tokenid 0
type	library, single

entry	TransLibraryEntry

library	geos
library	ui
library	ansic
library	impex
library	extgraph
library	giflib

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
