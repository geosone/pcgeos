##############################################################################
#
# prefmous32.gp -- the Mouse module of Preferences (prefmous.geo) in C
# (Port32/ABI.md 13cl): the parameters of prefmous.gp for gpgeode.  The
# 16-bit build keeps prefmous.gp.  (Not GPC_VERSION.)
#
##############################################################################
name prefmous.lib
longname "Mouse Module"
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
resource PrefMousUI 		object
resource Strings		shared lmem

export PrefMousGetPrefUITree
export PrefMousGetModuleInfo

export	PrefMousDialogClass
export	PrefMousTriggerClass
export	PrefMousListClass
export	PrefMousPortListClass
export	PrefMousDriverDialogClass
