##############################################################################
#
# wctest.gp -- the driver of the app.wclock test (Port32/Tests): a process
# that looks at World Clock (Appl/WClock, started by the UI through "[ui]
# execOnStartup") and reads the monikers of the times of its cities.
#
##############################################################################
name     wctest.app
longname "World Clock Test Driver"
tokenchars "WCTD"
tokenid    0
type   process, single
class  WCTProcessClass
library geos
library ui
library ansic
export wctState
export WCTStep
