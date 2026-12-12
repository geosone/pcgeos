#
# dust32.gp -- the parameters of dust.geo in C (dust.goc); the 16-bit
# build keeps dust.gp
#
name dust.lib
type appl, process, single
longname "Dust"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class DustProcessClass
appobj DustApp
export DustApplicationClass
resource AppResource object
