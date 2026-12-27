##############################################################################
#
# bstest.gp -- the driver of the app.bstartup test (Port32/Tests/Appl/
# test_bstartup.c): a process that reads the screens of the Graphical
# Setup of the Bullet (Appl/Startup/BStartup) while the test touches the
# screen as the user would.
#
##############################################################################
name     bstest.app
longname "Bullet Startup Test Driver"
tokenchars "BSTD"
tokenid    0
type   process, single
class  BSTProcessClass
library geos
library ui
library ansic
export bstState
export BSTStep
export BSTKey
