#
# dustpref32.gp -- the parameters of dustpref.geo in C (dustpref.goc); the
# 16-bit build keeps dustpref.gp
#
name hopapf.lib
longname "Hopalong Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource HopalongOptions	object
export HopalongPrefGetPrefUITree
export HopalongPrefGetModuleInfo
