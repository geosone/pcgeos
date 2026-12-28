##############################################################################
#
# iftest.gp -- the driver of app.instf.install (Port32/Tests/Geode/iftest.goc)
#
##############################################################################
name     iftest.app
longname "Universal Installer Test Driver"
tokenchars "IFTD"
tokenid    0
type   process, single
class  IFTProcessClass
library geos
library ui
library text
library ansic
export iftState
export IFTStep
