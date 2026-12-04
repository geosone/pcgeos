#
# The pen library (pen.lib) in C, beside the asm (pen.gp for the 16-bit
# build): the ink object, its controller and the ink object that pastes
# as a bitmap to drag.  Not yet: the ink database routines.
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
resource AppTCMonikerResource	lmem read-only shared
resource AppTMMonikerResource	lmem read-only shared
resource AppTCGAMonikerResource	lmem read-only shared
resource InkControlUI		ui-object read-only shared
resource InkControlToolboxUI	ui-object read-only shared
resource ControlStrings		lmem read-only shared

export InkClass
export InkControlClass

export InkCompress
export InkDecompress
export InkMPClass
export InkGetBoundsInDigitizerCoords
export InkClipDigitizerCoordsInk
