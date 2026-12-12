#
# tiles32.gp -- the parameters of tiles.geo in C (tiles.goc); the 16-bit
# build keeps tiles.gp
#
name tiles.lib
type appl, process, single
longname "Tiles"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class TilesProcessClass
appobj TilesApp
export TilesApplicationClass
resource AppResource object
