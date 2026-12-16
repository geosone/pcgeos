##############################################################################
#
# heartest.gp -- the driver of the app.hearts test (Port32/Tests): a process
# that sends Hearts' objects (Appl/Games/Hearts, started by the UI through
# "[ui] execOnStartup") what the user would, from its own thread, and reads
# the decks back.
#
##############################################################################
name     heartest.app
longname "Hearts Test Driver"
tokenchars "HRTD"
tokenid    0
type   process, single
class  HETProcessClass
library geos
library ui
library ansic
export hetState
export HETStep
