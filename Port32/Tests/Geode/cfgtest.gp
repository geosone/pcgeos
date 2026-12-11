#
# cfgtest -- the application of the library.config test
# (Port32/Tests/Library/test_config.c): Pref objects of the
# configuration library with keys of its own ini category, a
# PrefTimeDateControl, and the steps the test runs.
#
name     cfgtest.app
longname "Config Test"
tokenchars "CFGT"
tokenid    0
type   appl, process, single
class  CFTProcessClass
appobj CfgApp
library geos
library ui
library text
library config
library ansic
resource AppResource ui-object
resource Interface ui-object
export cftState
export CFTStep
