##############################################################################
#
# sltest.gp -- the driver of the app.slides test (Port32/Tests): a
# process that sends the Slide Show's objects (Appl/Slides, started by the
# UI through "[ui] execOnStartup") what the user would, from its own
# thread.
#
##############################################################################
name     sltest.app
longname "Slide Show Test Driver"
tokenchars "SLTD"
tokenid    0
type   process, single
class  SLTProcessClass
library geos
library ui
library text
library ansic
export sltState
export SLTStep
