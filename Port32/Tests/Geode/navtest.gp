##############################################################################
name     navtest.app
longname "Navigate Test Process"
tokenchars "NVTD"
tokenid    0
type   appl, process, single
class  NTProcessClass
appobj NTApp
library geos
library ui
library ansic
library navigate
resource AppResource ui-object
resource NTObjects ui-object
export ntState
export NTStep
