##############################################################################
#
# sstor32.gp -- the parameters of sstor.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps sstor.gp.
#
##############################################################################
name            sstor.lib
longname        "Docfile (SS) Library"
type            library, single
tokenchars      "BBSS"
tokenid         16431
library         geos
library         ansic

export StgOpenDocfile
export StgCloseDocfile
export StgStorageOpen
export StgStorageClose
export StgStreamOpen
export StgStreamClone
export StgStreamRead
export StgStreamSeek
export StgStreamPos
export StgStreamGetLastError
export StgStreamClose
