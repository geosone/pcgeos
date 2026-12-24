##############################################################################
#
# gftest.gp -- the driver of the app.geofile test
# (Port32/Tests/Appl/test_geofile.c): a process that sends GeoFile's
# objects (Appl/GeoFile) what the user would.
#
##############################################################################
name     gftest.app
longname "GeoFile Test Driver"
tokenchars "GFTD"
tokenid    0
type   process, single
class  GFTProcessClass
library geos
library ui
library text
library ansic
library math
library cell
library parse
library ssheet
library ffile
export gftState
export GFTStep
