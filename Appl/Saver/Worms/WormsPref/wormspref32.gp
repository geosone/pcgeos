#
# wormspref32.gp -- the parameters of wormspref.geo in C (wormspref.goc); the
# 16-bit build keeps wormspref.gp
#
name wormspf.lib
longname "Worms Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource WormsOptions	object
export WormsPrefGetPrefUITree
export WormsPrefGetModuleInfo
