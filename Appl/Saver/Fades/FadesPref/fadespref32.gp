#
# fadespref32.gp -- the parameters of fadespre.geo in C (fadespref.goc); the
# 16-bit build keeps fadespref.gp
#
name fadespf.lib
longname "Fades Options"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
nosort
resource FadesOptions	object
export FadesPrefGetPrefUITree
export FadesPrefGetModuleInfo
