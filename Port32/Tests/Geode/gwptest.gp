##############################################################################
#
# gwptest.gp -- the driver of the app.gwpoker test (Port32/Tests): a process
# that sends Poker's objects (Appl/Games/GWPoker, started by the UI through
# "[ui] execOnStartup") what the user would, from its own thread, and checks
# the game against a model of poker of its own.
#
##############################################################################
name     gwptest.app
longname "Poker Test Driver"
tokenchars "GWPD"
tokenid    0
type   process, single
class  GWTProcessClass
library geos
library ui
library ansic
export gwtState
export GWTStep
