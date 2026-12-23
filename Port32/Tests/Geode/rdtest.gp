##############################################################################
#
# rdtest.gp -- the driver of the app.reader test (Port32/Tests): a process
# that sends Book Reader's objects (Appl/Reader, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread,
# and reads the mine array back.
#
##############################################################################
name     rdtest.app
longname "Book Reader Test Driver"
tokenchars "RDTD"
tokenid    0
type   process, single
class  RDProcessClass
library geos
library ui
library ansic
library conview
export rdState
export RDStep
