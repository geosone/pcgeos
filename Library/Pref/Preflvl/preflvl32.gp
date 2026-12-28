##############################################################################
#
# preflvl32.gp -- the User Level Module of Preferences (preflvl.lib) in C,
# for Port32 (Port32/ABI.md 13hp).  The 16-bit build keeps preflvl.gp;
# the entries are its.
#
##############################################################################
name preflvl.lib
longname "User Level Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library	ansic

nosort
resource PreflvlUI		ui-object
resource PreflvlMonikers	shared lmem read-only

export PreflvlGetPrefUITree
export PreflvlGetModuleInfo

export PreflvlDialogClass
