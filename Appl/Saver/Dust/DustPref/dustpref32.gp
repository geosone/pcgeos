#
# dustpref32.gp -- the parameters of dustpref.geo in C (dustpref.goc); the
# 16-bit build keeps dustpref.gp
#
name dustpf.lib
longname "Dust Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource DustOptions	object
export DustPrefGetPrefUITree
export DustPrefGetModuleInfo
