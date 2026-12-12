#
# sand32.gp -- the parameters of sand.geo in C (sand.goc); the 16-bit
# build keeps sand.gp
#
name sand.lib
type appl, process, single
longname "Sand"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class SandProcessClass
appobj SandApp
export SandApplicationClass
resource AppResource object
