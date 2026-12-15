##############################################################################
#
# pyrtest.gp -- the driver of the app.pyramid test (Port32/Tests): a process
# that sends Pyramid's objects (Appl/Games/Pyramid, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread,
# and reads the decks back.
#
##############################################################################
name     pyrtest.app
longname "Pyramid Test Driver"
tokenchars "PYRD"
tokenid    0
type   process, single
class  PYTProcessClass
library geos
library ui
library ansic
export pytState
export PYTStep
