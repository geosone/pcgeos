#
# stars32.gp -- the parameters of stars.geo in C (stars.goc); the 16-bit
# build keeps stars.gp
#
name stars.lib
type appl, process, single
longname "Stars"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class  StarsProcessClass
appobj StarsApp
export StarsApplicationClass
resource AppResource object
