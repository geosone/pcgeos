#
# worms32.gp -- the parameters of worms.geo in C (worms.goc); the 16-bit
# build keeps worms.gp
#
name worms.lib
type appl, process, single
longname "Worms"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class WormsProcessClass
appobj WormsApp
export WormsApplicationClass
resource AppResource object
