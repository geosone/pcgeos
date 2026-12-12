##############################################################################
#
# chtest.gp -- the driver of the app.charm test (Port32/Tests): a process
# that sends the Character Map's objects (Appl/Charm, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     chtest.app
longname "Character Map Test Driver"
tokenchars "CHTD"
tokenid    0
type   process, single
class  CHTProcessClass
library geos
library ui
library text
library ansic
export chtState
export CHTStep
