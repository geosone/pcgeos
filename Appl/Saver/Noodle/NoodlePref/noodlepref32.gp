#
# noodlepref32.gp -- the parameters of noodlepr.geo in C (noodlepref.goc); the
# 16-bit build keeps noodlepref.gp
#
name noodlepf.lib
longname "Noodle Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource  NoodleOptions	object
export NoodlePrefGetPrefUITree
export NoodlePrefGetModuleInfo
