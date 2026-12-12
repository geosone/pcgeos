##############################################################################
#
# preffont32.gp -- the Font module of Preferences (Port32), beside
# preffont.gp for the 16-bit build.  The module is C already; the
# resources and exports are preffont.gp's, the entries (PMET_FETCH_UI,
# PMET_GET_MODULE_INFO) by their C names.  Port32/ABI.md 13cm.
#
##############################################################################
name preffont.lib
longname "Font Module"
tokenchars "PREF"
tokenid 0
type	library, single, c-api
library	geos
library	ui
library config
library ansic
nosort
resource DialogResource ui-object
resource Strings		shared lmem read-only
resource APPHCMONIKERRESOURCE	shared lmem read-only
resource APPLCMONIKERRESOURCE	shared lmem read-only
resource APPLMMONIKERRESOURCE	shared lmem read-only
resource APPLCGAMONIKERRESOURCE	shared lmem read-only
export PFGetPrefUITree
export PFGetModuleInfo
export PFItemClass
export PFDynamicListClass
export PFItemGroupClass
export PFDialogClass
export PFDeleteTriggerClass
