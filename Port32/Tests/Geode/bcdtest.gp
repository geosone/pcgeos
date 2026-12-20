##############################################################################
#
# bcdtest.gp -- the driver of the app.bbxcd test (Port32/Tests): a process
# that does to the Breadbox CD Player (Appl/Breadbox/bbxcd, started by the UI
# through "[ui] execOnStartup") what the user does, from its own thread.
#
##############################################################################
name     bcdtest.app
longname "Breadbox CD Player Test Driver"
tokenchars "BCDD"
tokenid    0
type   process, single
class  BCDProcessClass
library geos
library ui
export bcdState
export BCDStep
