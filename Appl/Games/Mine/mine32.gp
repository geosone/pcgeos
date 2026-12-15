##############################################################################
#
# mine32.gp -- Mine Sweeper in C (Port32), beside the asm (msweep.gp for
# the 16-bit build).  The UI and the monikers come from mine.ui (uic -g);
# the sounds are in input.goc.  Port32/ABI.md 13cs.
#
##############################################################################
name mine.app
longname "Mine Sweeper"
type	appl, process, single
class	MineProcessClass
appobj	MineApp

# (as msweep.gp)
heapspace 3955
tokenchars "MINE"
tokenid 0

library	geos
library	game
library	ui
library	sound
library	ansic

resource AppResource object
resource Interface object
resource AppVisObjectResource object
resource AppMonikerResource lmem shared read-only

export MineApplicationClass
export MineFieldClass
# the game's state, for the app.mine test (Port32/Tests): the mine
# array, its size, the tiles left, the clock and its timer
export MineArray
export MineArraySize
export TilesLeft
export MineTime
export MineTimerHandle
