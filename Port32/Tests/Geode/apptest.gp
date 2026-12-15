##############################################################################
#
# apptest.gp -- the driver of app.<name> tests of applications that have no
# driver of their own (Port32/Tests): one generic process, whatever the
# application (Geode/apptest.goc).
#
##############################################################################
name     apptest.app
longname "Application Test Driver"
tokenchars "ATSD"
tokenid    0
type   process, single
class  ATSProcessClass
library geos
library ui
library ansic
export atState
export ATSStep
