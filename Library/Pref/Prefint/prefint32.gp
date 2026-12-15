##############################################################################
#
# prefint32.gp -- the Browser module of Preferences (prefint.geo) in C
# (Port32/ABI.md 13ck): the parameters of prefint.gp for gpgeode.  The
# 16-bit build keeps prefint.gp.
#
##############################################################################
name prefint.lib
longname "Internet"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic
nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefIntUI 		ui-object
resource Strings		shared lmem read-only
export PrefIntGetPrefUITree
export PrefIntGetModuleInfo
export PrefIntDialogClass
export PrefModemDialogClass
