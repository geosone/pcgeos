# prefsndn32.gp -- the Sound Module (new) of Preferences for Port32: the
# entries under their C names.
name prefsndn.lib
longname "Sound Module"
tokenchars "PREF"
tokenid 0
type    library, single
library geos
library ui
library ansic
library config
library sound
resource BASEINTERFACE ui-object
resource MONIKERRESOURCE        lmem read-only shared
resource REBOOTSTRINGRESOURCE	lmem read-only shared
export PrefGetOptrBox
export PrefGetModuleInfo
export  PrefDialogMMClass
export	PrefItemGroupMMClass
usernotes "(c) 1998-2000 Dirk Lausecker"
