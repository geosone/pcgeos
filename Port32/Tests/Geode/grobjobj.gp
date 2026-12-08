##############################################################################
#
# grobjobj.gp -- a process geode for the library.grobj test (Port32/Tests):
# a GrObjBody with its attribute manager in a VM file, a GrObjHead, the
# shapes created, drawn into bitmaps, changed, selected, grouped, undone,
# copied and pasted, saved and read again.
#
##############################################################################
name     grobjobj.app
longname "GrObj Test Process"
tokenchars "GROT"
tokenid    0
type   process, single
class  GOTProcessClass
appobj GOTApp
library geos
library ui
library grobj
library spline
library bitmap
library text
resource GOTObjects object
resource GOTBodyGOAM object read-only shared
export gotState
export GOTStep
