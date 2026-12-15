##############################################################################
#
# sokotest.gp -- the driver of the app.taipei test (Port32/Tests/Appl/
# test_taipei.c): a process of its own that plays Taipei Mahjongg
# (Appl/Games/Taipei) as the user does; see sokotest.goc.
#
##############################################################################
name     sokotest.app
longname "Sokoban Test Driver"
tokenchars "SKTD"
tokenid    0
type   process, single
class  SKTProcessClass
library geos
library ui
library ansic
export sktState
export SKTStep
