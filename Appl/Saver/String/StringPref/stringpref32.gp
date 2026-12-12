#
# stringpref32.gp -- the parameters of stringpr.geo in C (stringpref.goc); the
# 16-bit build keeps stringpref.gp
#
name stringpf.lib
longname "String Art Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource StringOptions	object
export StringPrefGetPrefUITree
export StringPrefGetModuleInfo
