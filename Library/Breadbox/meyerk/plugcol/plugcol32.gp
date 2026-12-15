##############################################################################
#
# plugcol32.gp -- the parameters of plugcol.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps plugcol.gp.
#
##############################################################################
name plugcol.lib
longname    "Plug-In Collection"
tokenchars  "FMTL"
tokenid     0
type    library, single
resource FMUI lmem read-only shared
resource CAUI ui-object shared
resource DIALOGUI ui-object shared
stack 6000
library geos
library ui
library ansic
library text
library easyarr

export GetThoseTools
export ChangeAttrsEntry
export TestIfDir
export ChangeAttrs
