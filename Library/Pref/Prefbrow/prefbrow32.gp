##############################################################################
#
# prefbrow32.gp -- the Browser module of Preferences (prefbrow.geo) in C
# (Port32/ABI.md 13ck): the parameters of prefbrow.gp for gpgeode.  The
# 16-bit build keeps prefbrow.gp.
#
##############################################################################
name prefbrow.lib
longname "Browser Module"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic
nosort
resource PrefbrowUI 		ui-object
resource PrefbrowMonikers	shared lmem read-only
export PrefbrowGetPrefUITree
export PrefbrowGetModuleInfo
export PrefbrowDialogClass
