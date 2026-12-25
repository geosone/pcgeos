##############################################################################
#
# fctest.gp -- the driver of the app.freecell test (Port32/Tests/Appl/
# test_freecell.c): a process of its own that sends FreeCell's objects what
# the user would and reports what it finds.
#
##############################################################################
name     fctest.app
longname "FreeCell Test Driver"
tokenchars "FCTD"
tokenid    0
type   process, single
class  FCTProcessClass
library geos
library ui
library ansic
export fctState
export FCTStep
