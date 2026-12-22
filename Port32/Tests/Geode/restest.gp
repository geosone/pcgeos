##############################################################################
#
# restest.gp -- the driver of the app.resedit.build test (Port32/Tests): a
# process that sends ResEdit's objects (Appl/Tools/Localize, started by the
# UI through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     restest.app
longname "ResEdit Test Driver"
tokenchars "RETD"
tokenid    0
type   process, single
class  RETProcessClass
library geos
library ui
library text
library ansic
library spool
export retState
export RETStep
resource PrintStubResource ui-object
