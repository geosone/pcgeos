#
# qixpref32.gp -- the parameters of qixpref.geo in C (qixpref.goc); the
# 16-bit build keeps qixpref.gp
#
name qixpf.lib
longname "Qix Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource QixOptions	object
export QixPrefGetPrefUITree
export QixPrefGetModuleInfo
