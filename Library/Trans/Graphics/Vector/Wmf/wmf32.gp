##############################################################################
#
# wmf32.gp -- the Windows metafile library (wmf.lib) in C (Port32/ABI.md):
# the parameters of wmf.gp for gpgeode.  The 16-bit build keeps wmf.gp.
# The one entry is that of wmf.gp (VECTOR_IMPORT in wmf.def), which impex
# calls through ImpexImportFromMetafile.  The library has no entry routine
# (the asm's neither) and no resources of its own.
#
##############################################################################
name wmf.lib
longname "wmf"
tokenchars "TLVM"
tokenid 0
type	library, single

library	geos
library	ui
library	ansic
library impex

export ImportVectorConvertToTransferItem
