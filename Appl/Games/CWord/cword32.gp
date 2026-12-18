##############################################################################
#
# cword32.gp -- Crossword (cword.app) in C (Port32/ABI.md 13dj): the
# parameters for gpgeode; the 16-bit build keeps cword.gp.  The engine
# as a library for its test is cwordeng32.gp.
#
##############################################################################
name cword.app

longname "Crossword"

type	appl, process, single

class	CwordProcessClass

appobj	CwordApp

tokenchars "CWRD"
tokenid 0

heapspace 68k

library	geos
library	ui
library	ansic
library	compress
library	wav

resource CwordAppResource 		object
resource CwordInterfaceResource		object
resource CwordClueListResource		object
resource CwordVisResource		object
resource CwordFileResource		object
resource CwordQuickTipsResource		object
resource CwordStrings			lmem shared read-only

resource AppSCMonikerResource 		lmem read-only shared

export CwordClueListClass
export CwordBoardClass
export CwordFileBoxClass
export CwordVisContentClass
export CwordGenViewClass
export CwordGenPenInputControlClass
export CwordFilteredFileSelectorClass
export CwordFileSelectorInteractionClass
export CwordApplicationClass

# what the test driver (cwordtest) uses of the engine
export FileLoadPuzzleSource
export EngineGetPuzzleDimensions
export EngineGetCellFlags
export EngineMapAGCToCellToken
export EngineGetSolutionLetter
export EngineSetUserLetter
export EngineGetFirstExistentNonHoleCell
export EngineGetUserLetter
export EngineMapCellTokenToClueToken
export EngineGetClueText
export EngineGetFirstClueTokenAcross
export EngineGetNextClueTokenAcross
export cwordLastError
export EngineClearAllCells
export CwordGetLastError
