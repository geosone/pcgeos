##############################################################################
#
# prefuic32.gp -- the Change UI Module of Preferences (prefuic.lib) in C,
# for Port32 (Port32/ABI.md 13hq).  The 16-bit build keeps prefuic.gp;
# the entries are its.
#
##############################################################################
name prefuic.lib
longname "Change UI Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library color
library	ansic

nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefUICUI		ui-object
resource Strings		shared lmem

export PrefUICGetPrefUITree
export PrefUICGetModuleInfo

export PrefUICDialogClass
export PrefUICColorSelectorClass
export PrefColorsSampleClass
