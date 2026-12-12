#
# meltpref32.gp -- the parameters of meltpref.geo in C (meltpref.goc); the
# 16-bit build keeps meltpref.gp
#
name meltpf.lib
longname "Melt Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource MeltOptions	object
export MeltPrefGetPrefUITree
export MeltPrefGetModuleInfo
