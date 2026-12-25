##############################################################################
#
# ntktest.gp -- the driver of the app.ntaker test (Port32/Tests): a
# process that sends Note Taker's objects (Appl/Note Taker, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     ntktest.app
longname "Note Taker Test Driver"
tokenchars "NTKD"
tokenid    0
type   process, single
class  NTKProcessClass
library geos
library ui
library text
library pen
library ansic
export ntkState
export NTKStep
