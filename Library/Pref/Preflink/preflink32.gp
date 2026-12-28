##############################################################################
#
# preflink32.gp -- the Link Module of Preferences (preflink.lib) in C, for
# Port32 (Port32/ABI.md 13hv).  The 16-bit build keeps preflink.gp; the
# entries are its.
#
##############################################################################
name preflink.lib
longname "Preferences Link Module"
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
resource LinkUI ui-object
resource Strings shared lmem read-only

export PrefLinkGetPrefUITree
export PrefLinkGetModuleInfo

export PrefDriveListClass
export DriveLetterClass
export PrefLinkDialogClass
export PrefLinkConnectItemGroupClass
