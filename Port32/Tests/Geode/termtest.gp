##############################################################################
#
# termtest.gp -- the driver of the app.term test (Port32/Tests): a process
# that sends GeoComm's objects (Appl/Term, started by the UI through
# "[ui] execOnStartup") what the user would and reads its screen back,
# from its own thread.
#
##############################################################################
name     termtest.app
longname "GeoComm Test Driver"
tokenchars "TMTD"
tokenid    0
type   process, single
class  TMTProcessClass
library geos
library ui
library ansic
export tmtState
export TMTStep
