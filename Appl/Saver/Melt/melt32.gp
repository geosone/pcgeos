#
# melt32.gp -- the parameters of melt.geo in C (melt.goc); the 16-bit
# build keeps melt.gp
#
name melt.lib
type appl, process, single
longname "Melt"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class MeltProcessClass
appobj MeltApp
export MeltApplicationClass
resource AppResource object
