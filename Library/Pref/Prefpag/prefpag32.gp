# prefpag32.gp -- the parameters of prefpag.geo in C (prefpag.goc); the
# 16-bit build keeps prefpag.gp
name prefpag.lib
longname "Pager Module"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
library	ansic
resource PrefPagUI		ui-object
resource Strings		shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource 	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
export PrefPagGetPrefUITree
export PrefPagGetModuleInfo
export PrefPagDialogClass
export PrefPagDynamicListClass
