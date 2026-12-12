##############################################################################
#
# pftest.gp -- the driver of the app.perf test (Port32/Tests): a process
# that sends the Performance Meter's objects (Appl/Perf, started by the
# UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     pftest.app
longname "Performance Meter Test Driver"
tokenchars "PFTD"
tokenid    0
type   process, single
class  PFTProcessClass
library geos
library ui
library color
library ansic
export pftState
export PFTStep
