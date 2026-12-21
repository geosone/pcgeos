##############################################################################
#
# mcrtest.gp -- the driver of the app.macror test (Port32/Tests): a process
# that does to the Macro Recorder (Appl/Breadbox/MacroR, started by the UI
# through "[ui] execOnStartup") what the user does, from its own thread:
# keys, pointer moves and buttons to the input manager, and a monitor on the
# way out that sees what reaches the applications.
#
##############################################################################
name     mcrtest.app
longname "Macro Recorder Test Driver"
tokenchars "MCRD"
tokenid    0
type   process, single
class  MCRProcessClass
library geos
library ui
export mcrState
export MCRStep
