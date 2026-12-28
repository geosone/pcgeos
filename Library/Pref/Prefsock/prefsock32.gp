##############################################################################
#
# prefsock32.gp -- the Socket Module of Preferences (prefsock.lib) in C,
# for Port32 (Port32/ABI.md 13hr).  The 16-bit build keeps prefsock.gp;
# the entries are its.
#
##############################################################################
name prefsock.lib
longname "Socket Module"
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
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefSocketUI 		ui-object
resource Strings		shared lmem

export PrefSocketGetPrefUITree
export PrefSocketGetModuleInfo

export PrefSocketDialogClass
export PrefSocketEditClass
