##############################################################################
#
# preflf32.gp -- the Look & Feel Module of Preferences (preflf.lib) in C,
# for Port32 (Port32/ABI.md 13hw).  The 16-bit build keeps preflf.gp; the
# entries are its (the GPC_VERSION resources are not part of the port).
#
##############################################################################
name preflf.lib
longname "Look & Feel Module"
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
resource PrefLFUI 		ui-object
resource Strings		shared lmem read-only

export PrefLFGetPrefUITree
export PrefLFGetModuleInfo

export PrefFontItemGroupClass
export PrefLFDialogClass
export PrefMinuteValueClass
export PrefLFSameBooleanGroupClass
export PrefWidthValueClass
