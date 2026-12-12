#
# dribblepref32.gp -- the parameters of dribblep.geo in C (dribblepref.goc); the
# 16-bit build keeps dribblepref.gp
#
name dribpf.lib
longname "Dribble Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource DribbleOptions	object
export DribblePrefGetPrefUITree
export DribblePrefGetModuleInfo
