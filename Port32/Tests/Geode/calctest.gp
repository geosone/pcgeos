##############################################################################
#
# calctest.gp -- the driver of the app.calcui test (Port32/Tests): a
# process that sends the Calculator's objects (Appl/Calc, started by the
# UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     calctest.app
longname "Calc Test Driver"
tokenchars "CCTD"
tokenid    0

type   process, single
class  CCTProcessClass

library geos
library ui
library text
library math
library ansic

export cctState
export CCTStep
