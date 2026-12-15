##############################################################################
#
# taitest.gp -- the driver of the app.taipei test (Port32/Tests/Appl/
# test_taipei.c): a process of its own that plays Taipei Mahjongg
# (Appl/Games/Taipei) as the user does; see taitest.goc.
#
##############################################################################
name     taitest.app
longname "Taipei Test Driver"
tokenchars "TATD"
tokenid    0
type   process, single
class  TATProcessClass
library geos
library ui
library ansic
export tatState
export TATStep
