##############################################################################
#
# svtest.gp -- the saver of the library.saver test
# (Port32/Tests/Library/test_saver.c): a minimal screen saver on the
# saver library, in SYSTEM/SAVERS.
#
##############################################################################
name     svtest.app
longname "Saver Test"
tokenchars "SSAV"
tokenid    0
type   appl, process, single
class  SVProcessClass
appobj SVApp
library geos
library ui
library text
library saver
library ansic
resource AppResource ui-object
export svState
export SVStep
