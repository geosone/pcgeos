##############################################################################
name     hyptest.app
longname "Hyperlink Test Process"
tokenchars "HYTD"
tokenid    0
type   appl, process, single
class  HTProcessClass
appobj HTApp
library geos
library ui
library text
library ansic
library hyprlnk
resource AppResource ui-object
resource HTObjects ui-object
export htState
export HTStep
