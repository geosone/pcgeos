##############################################################################
#
# mntest.gp -- the driver of the app.msweep test (Port32/Tests): a process
# that sends Mine Sweeper's objects (Appl/Games/Mine, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread,
# and reads the mine array back.
#
##############################################################################
name     mntest.app
longname "Mine Sweeper Test Driver"
tokenchars "MNTD"
tokenid    0
type   process, single
class  MNTProcessClass
library geos
library ui
library ansic
export mntState
export MNTStep
