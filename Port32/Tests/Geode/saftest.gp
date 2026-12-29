##############################################################################
#
# saftest.gp -- the application of the app.saftest test (Port32/Tests/Appl):
# the objects of the GeoSafari library (Library/Safari) in a primary window;
# see saftest.goc.
#
##############################################################################
name     saftest.app
longname "GeoSafari Library Test"
tokenchars "SFTD"
tokenid    0
type   appl, process, single
class  SFTProcessClass
appobj SftApp
library geos
library ui
library ansic
library safari
resource AppResource ui-object
resource Interface ui-object
resource TestBitmaps lmem shared read-only
