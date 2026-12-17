name sokoban.app
longname "Sokoban"
type	appl, process, single
class	SokobanProcessClass
appobj	SokobanApp
tokenchars "SOKO"
tokenid 0
heapspace 60k
stack 2000
library	geos
library	ui
library	ansic
library	game
library	sound
resource AppResource		object
resource Interface		object
resource MapResource		object
resource Screens1To15		lmem read-only shared
resource Screens16To30		lmem read-only shared
resource Screens31To45		lmem read-only shared
resource Screens46To60		lmem read-only shared
resource Screens61To75		lmem read-only shared
resource Screens76To90		lmem read-only shared
resource AppMonikerResource	lmem shared read-only
resource DocUI			object
resource EditorInterface	object
resource SokobanStrings		lmem shared read-only
resource AppSCMonikerResource	lmem shared read-only
export	MapContentClass
export	SokobanApplicationClass
export	MapViewClass
export	currentMap
export	level
export	moves
export	pushes
export	gameState
export	saveMap
export	walkInfo
export	soundOption
export vmFileHandle
export	SokobanHighScoreClass
export	SokobanScore
export	EditContentClass
export	editorMap
