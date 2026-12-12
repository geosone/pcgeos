#
# flamepref32.gp -- the parameters of flamepre.geo in C (flamepref.goc); the
# 16-bit build keeps flamepref.gp
#
name flamepf.lib
longname "Flame Fractal Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource FlameOptions	object
export FlamePrefGetPrefUITree
export FlamePrefGetModuleInfo
