##############################################################################
#
# prefpm32.gp -- the Power Module of Preferences (prefpm.lib) in C, for
# Port32 (Port32/ABI.md 13hs).  The 16-bit build keeps prefpm.gp; the
# entries are its.
#
##############################################################################
name prefpm.lib
longname "Power Management Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library	ansic

nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource PrefPowerUI		ui-object
resource Strings		shared lmem

export PrefPowerGetPrefUITree
export PrefPowerGetModuleInfo

export PrefPowerDialogClass
export DriverStatusDialogClass
