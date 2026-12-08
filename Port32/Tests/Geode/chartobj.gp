##############################################################################
#
# chartobj.gp -- a process geode for the library.chart test (Port32/Tests):
# a ChartBody (the GrObjBody of a spreadsheet document) with its
# attribute manager in a VM file, charts created from chart data blocks
# as the spreadsheet builds them, drawn into bitmaps, changed, updated,
# selected, copied, saved and read again.
#
##############################################################################
name     chartobj.app
longname "Chart Test Process"
tokenchars "CHOT"
tokenid    0
type   process, single
class  CHTProcessClass
appobj CHTApp
library geos
library ui
library math
library grobj
library spline
library text
library chart
resource CHTObjects object
resource CHTBodyGOAM object read-only shared
export chtState
export CHTStep
