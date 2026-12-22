##############################################################################
#
# bjack32.gp -- the parameters of BlackJack for the Port32 build.  The
# 16-bit build keeps bjack.gp (the asm); the C port (bjack.goc,
# bjackGame.goc, bjackSound.goc) has the same libraries, resources and
# classes, plus ansic.
#
##############################################################################
name bjack.app
longname "Black Jack"
type	appl, process, single
heapspace 5000
class	BJackProcessClass
appobj	BJackApp
tokenchars "BJAK"
tokenid 0
library	geos
library	ui
library text
library game
library sound
library wav
library cards
library ansic
resource AppResource ui-object
resource StuffResource object
resource Interface ui-object
resource AppMonikerResource	lmem read-only shared
export BJackGameClass
export MyDeckClass
export BJackHighScoreClass
export BJackInteractionClass
