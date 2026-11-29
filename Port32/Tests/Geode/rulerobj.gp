##############################################################################
#
# rulerobj.gp -- a process geode for the library.ruler test (Port32/Tests):
# rulers of the ruler library drawn into bitmaps.
#
##############################################################################
name     rulerobj.app
longname "Ruler Test Process"
tokenchars "RLOT"
tokenid    0
type   process, single
class  ROProcessClass
library geos
library ui
library ruler
library text
resource ROObjects object
export roState
export ROStep
