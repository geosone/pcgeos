##############################################################################
#
# gamobj.gp -- a process geode for the library.game test (Port32/Tests):
# a game content, a high score object, the random numbers.
#
##############################################################################
name     gamobj.app
longname "Game Test Process"
tokenchars "GMOT"
tokenid    0
type   appl, process, single
class  GOProcessClass
appobj GOApp
library geos
library ui
library game
resource AppResource ui-object
resource GOObjects ui-object
export goState
export GOStep
