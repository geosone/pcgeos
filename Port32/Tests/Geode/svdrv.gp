#
# svdrv.gp -- the driver of the library.saver.<name> tests (Port32/
# Tests/Library/test_savers.c): watches a screen saver of Appl/Saver
#
name     svdrv.app
longname "Saver Test Driver"
tokenchars "SVDT"
tokenid    0
type   process, single
class  SVDProcessClass
library geos
library ui
library saver
library config
export svdState
export SVDStep
