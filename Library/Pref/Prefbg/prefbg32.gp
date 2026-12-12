##############################################################################
#
# prefbg32.gp -- the Background module of Preferences (prefbg.geo) in C
# (Port32/ABI.md 13cl): the parameters of prefbg.gp for gpgeode.  The
# 16-bit build keeps prefbg.gp.  The convert library is loaded when a
# 1.X background is chosen (prefbgChooseList.goc), as the asm's
# "convert noload".
#
##############################################################################
name prefbg.lib
longname "Background Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library color
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic

nosort
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefBGUI 		object
resource Strings		shared lmem

export PrefBGGetPrefUITree
export PrefBGGetModuleInfo

export PrefBGDialogClass
export PrefBGChooseListClass
