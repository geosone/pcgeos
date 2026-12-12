##############################################################################
#
# prefintl32.gp -- the International module of Preferences (Port32),
# beside prefintl.gp for the 16-bit build: the libraries of the asm's
# UseLib (ui, config) and ansic; the entries (PMET_FETCH_UI,
# PMET_GET_MODULE_INFO) by their C names.  Port32/ABI.md 13cm.
#
##############################################################################
name prefintl.lib
longname "International Module"
tokenchars "PREF"
tokenid 0
type	library, single
library	geos
library	ui
library config
library ansic
nosort
resource PrefIntlCode		read-only code shared
resource AppHCMonikerResource	shared lmem read-only
resource AppLCMonikerResource	shared lmem read-only
resource AppLMMonikerResource	shared lmem read-only
resource AppLCGAMonikerResource	shared lmem read-only
resource PrefIntlUI 		object
resource Strings		shared lmem
export PrefIntlGetPrefUITree
export PrefIntlGetModuleInfo
export	PrefIntlDialogClass
export	CustomSpinClass
export PrefIntlFormatsChanged
