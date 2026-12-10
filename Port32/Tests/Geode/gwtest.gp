##############################################################################
#
# gwtest.gp -- the driver of the app.geowrite test (Port32/Tests): a
# process that sends GeoWrite's objects (Appl/GeoWrite, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     gwtest.app
longname "GeoWrite Test Driver"
tokenchars "GWTD"
tokenid    0
type   process, single
class  GWTProcessClass
library geos
library ui
library spool
library ruler
library text
library grobj
export gwtState
export GWTStep
