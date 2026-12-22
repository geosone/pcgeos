##############################################################################
#
# prsctest.gp -- the driver of the app.calendar test (Port32/Tests): a
# process that sends Calendar's objects (Appl/Calendar, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     prsctest.app
longname "Print to Screen Test Driver"
tokenchars "PSTD"
tokenid    0
type   process, single
class  PSTProcessClass
library geos
library ui
library ansic
export pstState
export PSTStep
