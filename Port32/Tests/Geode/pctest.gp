##############################################################################
#
# pctest.gp -- the application of library.parentc and
# library.pref.prefpntc (pctest.goc, Library/test_parentc.c)
#
##############################################################################
name     pctest.app
longname "Parental Control Test"
tokenchars "PCTT"
tokenid    0
type   appl, process, single
class  PCTProcessClass
appobj PcApp
library geos
library ui
library text
library config
library parentc
library ansic
resource AppResource ui-object
export pcState
export PCStep
export PCFind
export PCChild
export PCSetText
export PCTrigger
export PCSelect
export PCCount
export PCGetText
export PCCommand
