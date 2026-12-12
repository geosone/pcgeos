#
# tilespref32.gp -- the parameters of tilespre.geo in C (tilespref.goc); the
# 16-bit build keeps tilespref.gp
#
name tilespf.lib
longname "Tiles Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource TilesOptions	object
export TilesPrefGetPrefUITree
export TilesPrefGetModuleInfo
