#
# pmctest -- the application of the library.pref.* tests of the
# preference modules (Port32/Tests/Appl/test_pref_mods.c): it brings
# up a module from SYSTEM\PREF as PrefMgr does and works its dialog.
#
name     pmctest.app
longname "Pref Module Test"
tokenchars "PMCT"
tokenid    0
type   appl, process, single
class  PMTProcessClass
appobj PmtApp
library geos
library ui
library text
library config
library ansic
resource AppResource ui-object
resource Interface ui-object
export pmtState
export PMTStep
