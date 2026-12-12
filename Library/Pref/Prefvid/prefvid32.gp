##############################################################################
#
# prefvid32.gp -- the Video module of Preferences (prefvid.geo) in C
# (Port32/ABI.md 13cl): the parameters of prefvid.gp for gpgeode.  The
# 16-bit build keeps prefvid.gp.  (Not GPC_VERSION: no TV gadgets.)
#
##############################################################################
name prefvid.lib
longname "Video Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic

nosort
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefVidUI 		object
resource Strings		shared lmem

export PrefVidGetPrefUITree
export PrefVidGetModuleInfo

export	PrefVidDialogClass
export	PrefVidDeviceListClass
