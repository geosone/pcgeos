##############################################################################
#
# caltest.gp -- the driver of the app.calendar test (Port32/Tests): a
# process that sends Calendar's objects (Appl/Calendar, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     caltest.app
longname "Calendar Test Driver"
tokenchars "CLTD"
tokenid    0
type   process, single
class  CLTProcessClass
library geos
library ui
library text
library config
library ansic
export cltState
export CLTStep
