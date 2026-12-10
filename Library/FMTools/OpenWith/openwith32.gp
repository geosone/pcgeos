#
# The "Open DOS file using" tool of GeoManager (openwith.lib) on Port32
# (openwith.gp for the 16-bit build).  GeoManager calls the entries by
# their numbers (fmtool.goh: 0 fetches the tools), so they keep the
# order of openwith.gp; the C routines are exported under the names the
# 16-bit Pascal binding gave them ("as").
#
name openwith.lib

longname    "OpenWith"
tokenchars  "FMTL"
tokenid     0

type    library, single, c-api

resource FMUI lmem read-only shared
resource DialogUI object

library geos
library ui
library ansic

export GetThoseTools as GETTHOSETOOLS
export OpenWithToolActivated as OPENWITHTOOLACTIVATED

export OpenWithDialogClass
export OpenWithTriggerBoxClass
export ConfigureAppListClass
export ConfigureDialogClass
export OpenWithAppLaunchTriggerClass
