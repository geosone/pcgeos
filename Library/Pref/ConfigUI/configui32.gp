##############################################################################
#
# configui32.gp -- the Configure UI preference module (configui.lib) in
# C (configui.goc, configuiProgList.goc, configuiFileAssoc.goc,
# prefMinuteValue.goc; the UI of configui.ui by uic -g).  The 16-bit
# build keeps configui.gp.  The protocol is PREF_MODULE's (2.0, the
# PROTOCONST of local.mk), given in CMakeLists.txt.
#
##############################################################################
name configui.lib
longname "Configure UI Module"
tokenchars "PREF"
tokenid 0
type	library, single

library	geos
library	ui
library config
library color
library text
library ansic

resource AppHCMonikerResource	lmem read-only shared
resource AppLCMonikerResource	lmem read-only shared
resource AppLMMonikerResource	lmem read-only shared
resource AppLCGAMonikerResource	lmem read-only shared
resource ConfigUIUI		ui-object
resource Strings		lmem read-only shared
resource SchemeStrings		lmem read-only shared

#
# Exported routines.  These MUST be exported first, and they must be
# in the same order as the PrefModuleEntryType etype
#
export ConfigUIGetPrefUITree
export ConfigUIGetModuleInfo

export ConfigUIDialogClass
export ConfigUIListClass
export StartupListClass
export FileAssocListClass
export IconTokenListClass
export ConfigUICColorSelectorClass
export PrefColorsSampleClass
export PrefMinuteValueClass
export ConfigUIFontAreaClass
export ConfigUICSchemeListClass
export SectionsPrefClass
