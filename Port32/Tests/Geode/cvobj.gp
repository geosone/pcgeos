##############################################################################
name     cvobj.app
longname "ConView Test Process"
tokenchars "CVOT"
tokenid    0
type   appl, process, single
class  CVProcessClass
appobj CVApp
library geos
library ui
library ansic
library conview
resource AppResource ui-object
resource CVObjects ui-object
export cvState
export CVStep
