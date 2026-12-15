##############################################################################
#
# impdoc32.gp -- the parameters of impdoc.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps impdoc.gp.
#
##############################################################################
name impdoc.lib
longname "Document Import Library"
type library, single
entry LibraryEntry
tokenchars "MIMD"
tokenid 16431
library geos
library ansic
library ui

export MimeDrvNothing
export MimeDrvInfo
export MimeDrvMain
