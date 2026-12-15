#
# dustpref32.gp -- the parameters of dustpref.geo in C (dustpref.goc); the
# 16-bit build keeps dustpref.gp
#
name paletpf.lib
longname "Palette Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource PaletteOptions	object
export PalettePrefGetPrefUITree
export PalettePrefGetModuleInfo
