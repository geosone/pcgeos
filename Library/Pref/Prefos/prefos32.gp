##############################################################################
#
# prefos32.gp -- the Geos Module of Preferences (prefos.geo) in C
# (Port32/ABI.md 13ck): the parameters of prefos.gp for gpgeode.  The
# 16-bit build keeps prefos.gp.
#
##############################################################################
name prefos.lib
longname "Geos Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
# (Port32: the C library's routines of the port; ABI.md section 13bf)
library	ansic

nosort
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefOSUI ui-object
resource Strings		shared lmem read-only

# The module's entries (PrefModuleEntryType: PMET_FETCH_UI,
# PMET_GET_MODULE_INFO) first, in that order
export PrefOSGetPrefUITree
export PrefOSGetModuleInfo
export PrefOSSwapTextClass
