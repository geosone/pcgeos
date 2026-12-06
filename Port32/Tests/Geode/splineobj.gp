##############################################################################
#
# splineobj.gp -- a process geode for the library.spline test (Port32/Tests):
# splines of the spline library in an object block of a VM file, their
# points, bounds, attributes and pictures checked.
#
##############################################################################
name     splineobj.app
longname "Spline Test Process"
tokenchars "SPOT"
tokenid    0
type   process, single
class  SOProcessClass
library geos
library ui
library spline
export soState
export SOStep
# the class of the splines saved in the VM file
export TSplineClass
