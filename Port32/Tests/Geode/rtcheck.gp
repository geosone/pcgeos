##############################################################################
#
# rtcheck.gp -- the application of the runtree.boot test (Port32/Tests):
# started from WORLD of the installed run tree with GeoCalc, it checks
# what the tree's geos.ini started, writes DOCUMENT/rtcheck.txt and shuts
# GEOS down.
#
##############################################################################
name     rtcheck.app
longname "Run Tree Check"
tokenchars "RTCK"
tokenid    0
type   appl, process, single
class  RTCProcessClass
appobj RTCApp
library geos
library ui
library ansic
resource RTCAppObjects object
