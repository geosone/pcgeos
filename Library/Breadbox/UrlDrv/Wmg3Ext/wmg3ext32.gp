# wmg3ext32.gp -- the parameters of wmg3ext.gp for gpgeode (Port32/ABI.md): the
# exports have their C names. The 16-bit build keeps wmg3ext.gp.

name wmg3ext.lib
longname "External URL Driver"
tokenchars "URLD"
tokenid 16431

type library, single, c-api
entry LibraryEntry

library geos
library ansic
library ui

export URLDrvMain
export URLDrvAbort
export URLDrvInfo
export URLDrvFlush

resource HTMLResource shared lmem data
