##############################################################################
#
# prefspui32.gp -- the Specific UI Module of Preferences (prefspui.lib) in
# C, for Port32 (Port32/ABI.md 13hx).  The 16-bit build keeps prefspui.gp;
# the entries are its.
#
##############################################################################
name prefspui.lib
longname "Specific UI Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library ansic

nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefSpuiUI 		ui-object
resource PrefSpuiStrings	shared lmem

export PrefSpuiGetPrefSpuiTree
export PrefSpuiGetModuleInfo

export PrefSpuiDialogClass
export PrefSpuiDynamicListClass
export PSDescriptiveDLClass
