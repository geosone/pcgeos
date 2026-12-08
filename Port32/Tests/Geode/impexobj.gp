##############################################################################
#
# impexobj.gp -- the application of the library.impex test (Port32/Tests):
# the UI booted with the Motif specific UI starts it ("[ui]
# execOnStartup"); an ImportControl and an ExportControl of the impex
# library with the Ascii translation library.
#
##############################################################################
name     impexobj.app
longname "Impex Test"
tokenchars "IMPT"
tokenid    0
type   appl, process, single
class  IOProcessClass
appobj IOApp
library geos
library ui
library text
library impex
library ansic
resource IOAppObjects object
export ioState
export IOStep
export IOMetaImport
export IOMetaExport
export IOMirror
