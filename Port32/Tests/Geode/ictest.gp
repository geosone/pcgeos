##############################################################################
#
# ictest.gp -- the driver of app.icreat.open (Port32/Tests/Geode/ictest.goc)
#
##############################################################################
name     ictest.app
longname "Install Creator Test Driver"
tokenchars "ICTD"
tokenid    0
type   process, single
class  ICTProcessClass
library geos
library ui
library text
library ansic
export ictState
export ICTStep
