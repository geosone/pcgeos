##############################################################################
#
# clock32.gp -- the Clock in C (Port32), beside the asm (clock.gp for the
# 16-bit build).  The UI, the clock faces' regions and gstrings, the
# strings and the monikers come from clock.ui (uic -g); the moniker
# resources are LMem blocks.  The library the asm took through UseLib
# (color, for the color selector) is named here; ansic for the C
# library's routines.  Port32/ABI.md 13ce.
#
##############################################################################
name clock.app
longname "Clock"
type	process, appl, single
class	ClockClass
appobj	ClockAppObj
tokenchars "CLK$"
tokenid 0

# (as clock.gp)
heapspace 2500

library	geos
library	ui
library	color
library	ansic

resource ApplicationUI object
resource Interface object
resource DigitalUIResource object
resource SkeletonUIResource object
resource HermanUIResource object
resource AnalogUIResource object
resource AppSCMonikerResource lmem read-only shared
resource AppSMMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared
resource AppTCMonikerResource lmem read-only shared
resource AppTMMonikerResource lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared

export ClockAppClass
export VisClockClass
export VisDigitalClockClass
export VisHermanClockClass
export VisAnalogClockClass
export VisSkeletonClockClass
export ClockLocationListClass
export ClockColorSelectorClass
