##############################################################################
#
# dmptest.gp -- the driver of the app.dump test (Port32/Tests): a process
# that sends the Screen Dumper's objects (Appl/Dump, started by the UI
# through "[ui] execOnStartup") what the user would, from its own
# thread, and the dump keys to the input manager.
#
##############################################################################
name     dmptest.app
longname "Screen Dumper Test Driver"
tokenchars "DMTD"
tokenid    0
type   process, single
class  DMTProcessClass
library geos
library ui
library ansic
export dmtState
export DMTStep
