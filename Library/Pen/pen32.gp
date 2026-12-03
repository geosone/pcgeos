#
# The pen library (pen.lib) in C, beside the asm (pen.gp for the 16-bit
# build): the ink object.  Not yet: InkControlClass, InkMPClass and the
# ink database routines.
#
name pen.lib

library geos
library ui

type	library, single

longname	"Pen Support Library"
tokenchars	"PENL"
tokenid		0

resource Strings		lmem read-only shared
resource Cursors		lmem read-only shared
resource ControlStrings		lmem read-only shared

export InkClass

export InkCompress
export InkDecompress
export InkGetBoundsInDigitizerCoords
export InkClipDigitizerCoordsInk
