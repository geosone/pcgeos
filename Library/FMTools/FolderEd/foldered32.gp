#
# The folder icon editor tool of GeoManager (foldered.lib) on Port32
# (foldered.gp for the 16-bit build).  GeoManager calls the entries by
# their numbers (fmtool.goh: 0 fetches the tools), so they keep the
# order of foldered.gp; the C routines are exported under the names the
# 16-bit Pascal binding gave them ("as").
#
name foldered.lib

longname    "FolderEdTool"
tokenchars  "FMTL"
tokenid     0

type    library, single, c-api

resource FMTData lmem read-only shared
resource DialogUI ui-object shared

library geos
library ui
library ansic

export GetThoseTools as GETTHOSETOOLS
export FolderEdToolStart as FOLDEREDTOOLSTART

export FolderEdInteractionClass
export WordValueClass
