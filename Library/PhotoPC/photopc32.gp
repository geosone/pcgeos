##############################################################################
#
# photopc32.gp -- the parameters of photopc.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of photopc.gp.  The 16-bit build keeps photopc.gp.
#
##############################################################################
name photopc.lib
longname "PhotoPC Camera Library"
tokenchars "PPCL"
tokenid 17
type	library, single

library geos
library streamc
library ansic
exempt streamc

export	PPCOpen
export	PPCSetResolution
export	PPCSetFlash
export	PPCSnapShot
export	PPCErase
export	PPCEraseAll
export	PPCQuery
export	PPCCount
export	PPCGetFile
export	PPCClose

