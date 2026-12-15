##############################################################################
#
# easyarr32.gp -- the parameters of easyarr.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps easyarr.gp.
#
##############################################################################
name easyarr.lib
longname    "EasyArray Library"
tokenchars  "EALI"
tokenid     17
type    library, single
stack 2000
library geos
library ui
library ansic

export easyarrGetVMFile
export easyarrInit
export easyarrDestroy
export easyarrAppendEntry
export easyarrGetCount
export easyarrLockEntry
export easyarrUnlockEntry
