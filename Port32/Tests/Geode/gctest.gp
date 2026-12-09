##############################################################################
#
# gctest.gp -- the driver of the app.geocalc test (Port32/Tests): a
# process that sends GeoCalc's objects (Appl/GeoCalc, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     gctest.app
longname "GeoCalc Test Driver"
tokenchars "GCTD"
tokenid    0
type   process, single
class  GCTProcessClass
library geos
library ui
library spool
library math
library cell
library parse
library ruler
library text
library grobj
library chart
library ssheet
export gctState
export GCTStep
