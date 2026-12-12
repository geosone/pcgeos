#
# cfuitest -- the application of the library.pref.configui test
# (Port32/Tests/Appl/test_pref_configui.c): it brings up the Configure
# UI module (configui.geo) from SYSTEM\PREF as PrefMgr does and works
# its dialog.  Its objects are run by the process thread, as
# PrefMgr's (prefmgr.gp: "object", not "ui-object"): the module's copy
# is too, and adding it calls it back (a keyboard mnemonic path).
#
name     cfuitest.app
longname "Configure UI Test"
tokenchars "CFUT"
tokenid    0
type   appl, process, single
class  CFUProcessClass
appobj CfuApp
library geos
library ui
library text
library config
library ansic
resource AppResource object
resource Interface object
export cfuState
export CFUStep
export CFUAnswer
