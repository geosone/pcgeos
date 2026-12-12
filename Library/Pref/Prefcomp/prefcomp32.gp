##############################################################################
#
# prefcomp32.gp -- the Computer module of Preferences (prefcomp.geo) in
# C (Port32/ABI.md 13cl): the parameters of prefcomp.gp for gpgeode.
# The 16-bit build keeps prefcomp.gp.
#
##############################################################################
name prefcomp.lib
longname "Computer Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
# (prefcomp.gp's "driver serial" and "driver parallel": the module loads
# them at its entry, PrefCompEntry)
# (Port32: strcpy, strlen ... of the C port; ABI.md section 13bf)
library	ansic

nosort
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource ComputerUI ui-object
resource Strings		shared lmem read-only

entry	PrefCompEntry

export PrefCompGetPrefUITree
export PrefCompGetModuleInfo

export PrefCompMemItemClass
export PrefCompMemItemGroupClass
export PrefCompSerialValueClass
export PrefCompParallelItemGroupClass
