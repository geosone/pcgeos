#
# sandpref32.gp -- the parameters of sandpref.geo in C (sandpref.goc);
# the 16-bit build keeps sandpref.gp
#
name sandpf.lib
longname "Sand Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource SandOptions	object
export SandPrefGetPrefUITree
export SandPrefGetModuleInfo
