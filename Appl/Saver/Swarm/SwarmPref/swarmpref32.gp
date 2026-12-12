#
# swarmpref32.gp -- the parameters of swarmpref.geo in C (swarmpref.goc); the
# 16-bit build keeps swarmpref.gp
#
name swarmpf.lib
longname "Swarm Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource SwarmOptions	object
export SwarmPrefGetPrefUITree
export SwarmPrefGetModuleInfo
