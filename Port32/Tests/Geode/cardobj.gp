##############################################################################
#
# cardobj.gp -- a process geode for the library.cards test
# (Port32/Tests): a game with decks and a hand, a card back selector.
#
##############################################################################
name     cardobj.app
longname "Cards Test Process"
tokenchars "CDOT"
tokenid    0
type   appl, process, single
class  COProcessClass
appobj COApp
library geos
library ui
library text
library cards
library ansic
resource AppResource ui-object
resource COObjects ui-object
export coState
export COStep
