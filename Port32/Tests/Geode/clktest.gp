##############################################################################
#
# clktest.gp -- the driver of the app.clock test (Port32/Tests): a process
# that sends the Clock's objects (Appl/Clock, started by the UI through
# "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     clktest.app
longname "Clock Test Driver"
tokenchars "CKTD"
tokenid    0
type   process, single
class  CKTProcessClass
library geos
library ui
library color
library ansic
export cktState
export CKTStep
