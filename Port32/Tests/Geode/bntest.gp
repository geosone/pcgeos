##############################################################################
#
# bntest.gp -- the driver of the app.banner test (Port32/Tests): a process
# that sends GeoBanner's objects (Appl/Banner, started by the UI through
# "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     bntest.app
longname "Banner Test Driver"
tokenchars "BNTD"
tokenid    0
type   process, single
class  BNTProcessClass
library geos
library ui
library text
library spool
library ansic
export bntState
export BNTStep
