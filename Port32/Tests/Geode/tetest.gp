##############################################################################
#
# tetest.gp -- the driver of the app.tedit test (Port32/Tests): a process
# that sends the Text File Editor's objects (Appl/TEdit, started by the
# UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     tetest.app
longname "Text Editor Test Driver"
tokenchars "TETD"
tokenid    0
type   process, single
class  TETProcessClass
library geos
library ui
library text
library ansic
export tetState
export TETStep
