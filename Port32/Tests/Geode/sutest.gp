#
# sutest.gp -- the driver of the app.setup test (Port32/Tests/Appl/
# test_setup.c): reads the Graphical Setup's screens (Appl/Preferences/
# Setup) while the test presses the keys
#
name     sutest.app
longname "Setup Test Driver"
tokenchars "SUTD"
tokenid    0
type   process, single
class  SUTProcessClass
library geos
library ui
library ansic
export sutState
export SUTStep
export SUTKey
