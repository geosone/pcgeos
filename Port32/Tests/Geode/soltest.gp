##############################################################################
#
# soltest.gp -- the driver of the app.solitaire test (Port32/Tests): a process
# that sends Solitaire's objects (Appl/Games/Solitaire, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread,
# and reads the decks back.
#
##############################################################################
name     soltest.app
longname "Solitaire Test Driver"
tokenchars "SOLD"
tokenid    0
type   process, single
class  SOTProcessClass
library geos
library ui
library ansic
export sotState
export SOTStep
