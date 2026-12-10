#
# The link creation tool of GeoManager (linktool.lib) in C, beside the
# asm (linktool.gp for the 16-bit build).  GeoManager calls the entries
# by their numbers (fmtool.goh: 0 fetches the tools, the tool's
# routine number is 1), so they keep the order of linktool.gp.
#
name linktool.fmtl
type library, single

tokenchars "FMTL"
tokenid 0

longname "Link creation tool"

library geos
library ui
library shell

resource LinktoolUI object shared
resource LinktoolStrings lmem shared read-only

entry LinktoolEntry

export LinktoolFetchTools
export LinktoolToolActivated
export FileSelectorTextClass
