##############################################################################
#
# prefappl32.gp -- the Applications Module of Preferences (prefappl.lib)
# for Port32 (Port32/ABI.md 13ht), beside prefappl.gp for the 16-bit
# build: the entries under their C names, the user interface an
# ui-object resource.
#
##############################################################################
name prefappl.lib
longname "Applications Module"
tokenchars "PREF"
tokenid 0
type library, single
library geos
library ui
library config
library ansic
resource BASEINTERFACE ui-object
resource MONIKERRESOURCE lmem read-only shared
export PrefGetOptrBox
export PrefGetModuleInfo
export PrefApplDialogClass
