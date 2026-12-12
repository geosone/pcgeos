#
# bobbinpref32.gp -- the parameters of bobbinpr.geo in C (bobbinpref.goc); the
# 16-bit build keeps bobbinpref.gp
#
name bobbinpf.lib
longname "Bobbin Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource BobbinOptions	object
export BobbinPrefGetPrefUITree
export BobbinPrefGetModuleInfo
