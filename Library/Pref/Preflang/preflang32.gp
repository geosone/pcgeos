##############################################################################
#
# preflang32.gp -- the Language Module of Preferences (preflang.lib) in C,
# for Port32 (Port32/ABI.md 13hu).  The 16-bit build keeps preflang.gp;
# the entries are its, without the classes of the config library (the
# asm exported PrefIniDynamicListClass too).
#
##############################################################################
name preflang.lib
longname "Language Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config

nosort
resource AppLCMonikerResource	shared lmem read-only
resource PrefLangUI 		ui-object
resource Strings		shared lmem

export PrefLangGetPrefUITree
export PrefLangGetModuleInfo

export PrefLangDialogClass
export PrefLangIniDynamicListClass
