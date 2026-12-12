##############################################################################
#
# prefpntc32.gp -- the KidGuard module of Preferences (prefpntc.lib) in
# C, for Port32 (Port32/ABI.md 13cp).  The 16-bit build keeps
# prefpntc.gp; the entries are its.
#
##############################################################################
name prefpntc.lib
longname "KidGuard Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library parentc
library	ansic

nosort
resource AppLHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource MonikerResource	shared lmem read-only
resource ParentalControlUI	object
resource Strings		shared lmem read-only

export PrefCompGetPrefUITree
export PrefCompGetModuleInfo

export PrefPntCDialogClass
export PntCtrlItemGroupClass
export PCPrefInteractionClass
export PCSettingPrefInteractionClass
