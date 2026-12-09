##############################################################################
#
# gdtest.gp -- the driver of the app.geodraw test (Port32/Tests): a
# process that sends GeoDraw's objects (Appl/GeoDraw, started by the UI
# through "[ui] execOnStartup") what the user would, from its own thread.
#
##############################################################################
name     gdtest.app
longname "GeoDraw Test Driver"
tokenchars "GDTD"
tokenid    0
type   process, single
class  GDTProcessClass
library geos
library ui
library spool
library ruler
library text
library grobj
export gdtState
export GDTStep
