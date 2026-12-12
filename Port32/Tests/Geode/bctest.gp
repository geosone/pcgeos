##############################################################################
#
# bctest.gp -- the driver of the app.bigcalc test (Port32/Tests): a
# process that sends the Calculator's objects (Appl/BigCalc, started by
# the UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     bctest.app
longname "Calculator Test Driver"
tokenchars "BCTD"
tokenid    0
type   process, single
class  BCTProcessClass
library geos
library ui
library text
library math
library ansic
export bctState
export BCTStep
