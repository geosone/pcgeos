##############################################################################
#
# taipei32.gp -- Taipei Mahjongg in C (Port32), beside the asm (tiles.gp
# for the 16-bit build).  The UI, the board and the bitmaps come from
# taipei.ui (uic -g).  Port32/ABI.md 13ct.
#
##############################################################################
name taipei.app

longname "Taipei Mahjongg"

type	appl, process, single

class	TaipeiProcessClass

appobj	TaipeiApp

# (as tiles.gp)
heapspace  46k

tokenchars "TPMJ"
tokenid 0

library	geos
library	ui
library game

resource AppResource	object
resource Interface	object
resource AppInterface	object
resource DataResource	lmem shared
resource BitmapResource	lmem shared read-only
resource AppMonikerResource	lmem read-only shared

export	TaipeiContentClass
export	TaipeiTileClass
export	TaipeiApplicationClass
