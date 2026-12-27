##############################################################################
#
# mbuitest.gp -- the driver of app.<name> tests of applications that have no
# driver of their own (Port32/Tests): one generic process, whatever the
# application (Geode/mbuitest.goc).
#
##############################################################################
name     mbuitest.app
longname "Mailbox Display Test Driver"
tokenchars "MBUD"
tokenid    0
type   process, single
class  MBUProcessClass
library geos
library ui
library ansic
export mbState
export MBStep
library mailbox
library spool
