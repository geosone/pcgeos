##############################################################################
#
# ladtest.gp -- the driver of the app.ladder test (Port32/Tests): a process
# that sends GeoLadder's objects (Appl/Games/GeoLadder, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     ladtest.app
longname "GeoLadder Test Driver"
tokenchars "LDTD"
tokenid    0
type   process, single
class  LDTProcessClass
library geos
library ui
library ansic
export ldtState
export LDTStep
