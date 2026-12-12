#
# flame32.gp -- the parameters of flame.geo in C (flame.goc); the 16-bit
# build keeps flame.gp
#
name flame.lib
type appl, process, single
longname "Flame Fractal"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class FlameProcessClass
appobj FlameApp
export FlameApplicationClass
resource AppResource object
