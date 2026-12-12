##############################################################################
#
# prefsnd32.gp -- the Sound Module of Preferences (prefsnd.geo) in C
# (Port32/ABI.md 13ck): the parameters of prefsnd.gp for gpgeode.  The
# 16-bit build keeps prefsnd.gp.
#
##############################################################################
name prefsnd.lib
longname "Sound Module"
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
resource PrefSndUI ui-object
resource Strings		shared lmem read-only

# The module's entries (PrefModuleEntryType: PMET_FETCH_UI,
# PMET_GET_MODULE_INFO) first, in that order
export PrefSndGetPrefUITree
export PrefSndGetModuleInfo
export PrefSndDialogClass
