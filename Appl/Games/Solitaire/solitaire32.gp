##############################################################################
#
# solitaire32.gp -- Solitaire in C (Port32), beside the asm (soli.gp for the
# 16-bit build).  The UI and the monikers come from solitaire.ui (uic -g).
# Port32/ABI.md 13da.
#
##############################################################################
name solitaire.app
longname "Solitaire"
type	appl, process, single
class	SolitaireProcessClass
appobj	SolitaireApp
# (as soli.gp)
heapspace 1300
tokenchars "SOLI"
tokenid 0
library	geos
library	ui
library	cards
library	wav
library	sound
library	ansic
resource AppResource ui-object
resource StuffResource object
resource Interface ui-object
resource SolQuickTipsResource ui-object
resource AppLCMonikerResource ui-object read-only shared
resource AppSCMonikerResource ui-object read-only shared
resource AppLMMonikerResource ui-object read-only shared
resource AppSMMonikerResource ui-object read-only shared
resource AppYCMonikerResource ui-object read-only shared
resource AppYMMonikerResource ui-object read-only shared
resource AppSCGAMonikerResource ui-object read-only shared
export SolitaireClass
export SolitaireTalonClass
export SolitaireHandClass
export SolitaireDeckClass
