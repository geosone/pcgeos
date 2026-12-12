#
# blank32.gp -- the parameters of blank.geo in C (blank.goc); the 16-bit
# build keeps blank.gp
#
name blank.lib
type appl, process, single
longname "Blank"
tokenchars "SSAV"
tokenid 0
class BlankProcessClass
appobj BlankApp
library saver
library ui
library geos
resource AppResource object
