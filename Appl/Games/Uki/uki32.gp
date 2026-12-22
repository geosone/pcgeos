##############################################################################
#
# Uki (uki.app) for the 32-bit build, from uki.gp: the game is C (the
# .goc files beside the asm); the pointer images are in CursorResource of
# ukiMouse.goc.  uki.gp stays for the 16-bit build.
#
##############################################################################
name uki.app
longname "Uki"
tokenchars "UKIJ"
tokenid 0
type	appl, process, single
heapspace 3409
class	UkiProcessClass
appobj	UkiApp
library	geos
library	ui
library text
library sound
library ansic
resource UIApplication		ui-object
resource Interface		ui-object
resource ContentBlock		object
resource DataBlock		lmem read-only shared
resource CursorResource		data shared
resource AppMonikerResource	lmem read-only shared
export UkiContentClass
export UkiPrimaryClass
export ukiBoard
export ukiCells
export ukiPlayer1
export ukiPlayer2
export ukiWhoseTurn
export ukiGameOver
export ukiObstacles
export ukiMaxObstacles
export ukiComputerTwoPlayer
export ukiComputerPlayer
export ukiXStartCoord
export ukiYStartCoord
export ukiXEndCoord
export ukiYEndCoord
export ukiCellSize
export ukiHintMoveCoord
export ukiBestMoveCoord
export ukiKbdState
export ukiKbdVisible
export ukiGeneralValue2
export ukiPlayMode
export ukiMaxCells
