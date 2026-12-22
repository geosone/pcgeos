##############################################################################
#
# amatest.gp -- the driver of the app.amateur test (Port32/Tests/Appl/
# test_amateur.c): a process of its own that plays Amateur Night
# (Appl/Games/Amateur) as the user does; see amatest.goc.
#
##############################################################################
name     amatest.app
longname "Amateur Test Driver"
tokenchars "AMTD"
tokenid    0
type   process, single
class  AMTProcessClass
library geos
library ui
library ansic
export amtState
export AMTStep
