##############################################################################
#
# dextest.gp -- the driver of the app.geodex test (Port32/Tests): a
# process that sends GeoDex's objects (Appl/GeoDex, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     dextest.app
longname "GeoDex Test Driver"
tokenchars "DXTD"
tokenid    0
type   process, single
class  DXTProcessClass
library geos
library ui
library text
library ansic
export dxtState
export DXTStep
