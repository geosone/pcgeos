#
# The 1.X document upgrade tool of GeoManager (cvttool.fmtl) in C,
# beside the asm (cvttool.gp for the 16-bit build).  GeoManager calls
# the entries by their numbers (fmtool.goh: 0 fetches the tools, the
# tool's routine number is 1), Setup the third, so they keep the order
# of cvttool.gp.  The convert library is loaded when it is needed.
#
name cvttool.fmtl
type library, single

tokenchars "FMTL"
tokenid 0

longname "1.X VM Converter Tool"

library geos
library ui

resource AppLCMonikerResource shared lmem read-only
resource AppLMMonikerResource shared lmem read-only
resource AppLCGAMonikerResource shared lmem read-only
resource ConvertUI object shared
resource ConvertStrings lmem shared read-only

export ConvertFetchTools
export ConvertToolActivated
export ConvertToolActivatedNoFileManager
export ConvertCancelTriggerClass
