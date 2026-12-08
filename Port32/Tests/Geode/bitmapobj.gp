##############################################################################
#
# bitmapobj.gp -- a process geode for the library.bitmap test (Port32/Tests):
# VisBitmaps of the bitmap library in an object block of a VM file, their
# bitmaps created, drawn, edited with the tools, undone, copied and pasted,
# converted, saved and read again.
#
##############################################################################
name     bitmapobj.app
longname "Bitmap Test Process"
tokenchars "BMOT"
tokenid    0
type   process, single
class  BOProcessClass
library geos
library ui
library bitmap
export boState
export BOStep
# the class of the VisBitmaps saved in the VM file
export TBitmapClass
