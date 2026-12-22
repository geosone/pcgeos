##############################################################################
#
# gwpoker32.gp -- the parameters of Poker for the Port32 build.  The
# 16-bit build keeps gwpoker.gp (the asm); the C port (gwpoker.goc,
# pokerGame.goc, payoffDisplay.goc, pokerSound.goc) has the same
# libraries, resources and classes, plus text and ansic.
#
##############################################################################
name gwpoker.app
longname "Poker"
type	appl, process, single
heapspace 5000
class	PokerProcessClass
appobj	PokerApp
tokenchars "GPOK"
tokenid 0
library	geos
library	ui
library text
library game
library sound
library wav
library cards
library ansic
resource StuffResource object
resource Interface ui-object
resource AppMonikerResource	lmem read-only shared
export PokerGameClass
export PayoffDisplayClass
export InstDisplayClass
export PokerHighScoreClass
export PayoffVisCompClass
export PokerInteractionClass
