##############################################################################
#
# hprefcn32.gp -- the Connect module of Preferences (hprefcn.geo) in C
# (Port32/ABI.md 13en): the parameters of hprefcn.gp for gpgeode.  The
# 16-bit build keeps hprefcn.gp.
#
##############################################################################
name hprefcn.lib
longname "Connect Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
# (hprefcn.gp's "driver serial": the module loads it at its entry,
# HPrefCNEntry)
# (Port32: strcpy, strlen ... of the C port; ABI.md section 13bf)
library	ansic

nosort
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource HPrefCNUI ui-object
resource Strings		shared lmem

entry	HPrefCNEntry

export HPrefCNGetPrefUITree
export HPrefCNGetModuleInfo

export HPrefCNDialogClass
export PrefDriveListClass
export PrefCompSerialValueClass
