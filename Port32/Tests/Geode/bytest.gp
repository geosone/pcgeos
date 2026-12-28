##############################################################################
#
# bytest.gp -- the driver of the app.bindery test (Port32/Tests): a
# process that sends Bindery's objects (Appl/Bindery, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     bytest.app
longname "Bindery Test Driver"
tokenchars "BYTD"
tokenid    0
type   process, single
class  BYTProcessClass
library geos
library ui
library spool
library ruler
library text
library grobj
export byState
export BYTStep
