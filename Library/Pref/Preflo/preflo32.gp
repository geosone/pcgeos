##############################################################################
#
# preflo32.gp -- the Lights Out module of Preferences (preflo.geo) in C
# (Port32/ABI.md 13co): the parameters of preflo.gp for gpgeode.  The
# 16-bit build keeps preflo.gp.  (Not GPC_VERSION.)
#
# The net library (preflo.gp: "library net noload") is not in the port:
# preflo.goc loads it by name to see whether there is a network, as the
# asm did, and finds none.
#
##############################################################################
name preflo.lib
longname "Lights Out Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library saver
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic

nosort
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource LightsOutUI		object
resource Strings		shared lmem read-only

export PrefLOGetPrefUITree
export PrefLOGetModuleInfo

export PrefLODialogClass
export PrefLOPasswordTextClass
