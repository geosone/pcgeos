##############################################################################
#
# sctest.gp -- the driver of the app.sclock test (Port32/Tests): a process
# that looks at SysTray Clock (Appl/SysTray/SClock, started by the UI
# through "[ui] execOnStartup"), clicks the clock and reads its moniker.
#
##############################################################################
name     sctest.app
longname "SysTray Clock Test Driver"
tokenchars "SCTD"
tokenid    0
type   process, single
class  SCTProcessClass
library geos
library ui
library ansic
export sctState
export SCTStep
