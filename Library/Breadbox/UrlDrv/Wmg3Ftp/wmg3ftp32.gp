# wmg3ftp32.gp -- the parameters of wmg3ftp.gp for gpgeode (Port32/ABI.md): the
# exports have their C names. The 16-bit build keeps wmg3ftp.gp.

name wmg3ftp.lib
longname "FTP URL Driver"
tokenchars "URLD"
tokenid 16431

type library, single, c-api
entry WMG3FTPEntry

library geos
library ansic
library html4par
library socket
library ui

export URLDrvMain
export URLDrvAbort
export URLDrvInfo
export URLDrvFlush

resource HTMLResource shared lmem data
resource StatusResource shared lmem data
