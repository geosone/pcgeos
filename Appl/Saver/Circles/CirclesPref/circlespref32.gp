#
# circlespref32.gp -- the parameters of circlesp.geo in C (circlespref.goc); the
# 16-bit build keeps circlespref.gp
#
name circpf.lib
longname "Circles Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource CirclesOptions	object
export CirclesPrefGetPrefUITree
export CirclesPrefGetModuleInfo
