##############################################################################
#
# bjatest.gp -- the driver of the app.bjack test (Port32/Tests): a process
# that sends Black Jack's objects (Appl/Games/BJack, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread,
# and reads the decks, the texts and the game's instance data back.
#
##############################################################################
name     bjatest.app
longname "Black Jack Test Driver"
tokenchars "BJTD"
tokenid    0
type   process, single
class  BJTProcessClass
library geos
library ui
library ansic
export bjtState
export BJTStep
