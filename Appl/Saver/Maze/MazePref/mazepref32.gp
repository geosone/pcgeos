#
# mazepref32.gp -- the parameters of mazepref.geo in C (mazepref.goc); the
# 16-bit build keeps mazepref.gp
#
name mazepf.lib
longname "Maze Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource MazeOptions	object
export MazePrefGetPrefUITree
export MazePrefGetModuleInfo
