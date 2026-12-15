#
# dustpref32.gp -- the parameters of dustpref.geo in C (dustpref.goc); the
# 16-bit build keeps dustpref.gp
#
name pithpf.lib
longname "Pith Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource PithOptions	object
export PithPrefGetPrefUITree
export PithPrefGetModuleInfo
