##############################################################################
#
# gmtest.gp -- the driver of the app.geomanager test
# (Port32/Tests/Appl/test_geomanager.c, gmtest.goc)
#
##############################################################################
name     gmtest.app
longname "GeoManager Test Driver"
tokenchars "GMTD"
tokenid    0
type   process, single
class  GMTProcessClass
library geos
library ui
library shell
export gmtState
export GMTStep
