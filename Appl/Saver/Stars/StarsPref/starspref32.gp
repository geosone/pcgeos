#
# starspref32.gp -- the parameters of starspre.geo in C (starspref.goc); the
# 16-bit build keeps starspref.gp
#
name starspf.lib
longname "Stars Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource StarsOptions	object
export StarsPrefGetPrefUITree
export StarsPrefGetModuleInfo
