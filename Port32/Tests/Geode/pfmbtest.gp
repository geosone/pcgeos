##############################################################################
#
# pfmbtest.gp -- the application of the library.pref.* tests of the
# preference modules (Port32/Tests/Library/test_pref_mod.c): it loads a
# module of SYSTEM/PREF as PrefMgr does and works its dialog.
#
##############################################################################
name     pfmbtest.app
longname "Pref Module Test"
tokenchars "PFMB"
tokenid    0
type   appl, process, single
class  PFMProcessClass
appobj PfmApp
library geos
library ui
library text
library config
library saver
library ansic
resource AppResource ui-object
export pfmState
export PFMStep
