##############################################################################
#
# freecell32.gp -- freecell.gp for Port32: FreeCell in C (freecell.goc,
# freecellGame.goc, freecellSound.goc, after the asm of the same names),
# the UI from freecell.ui (uic -g).  The 16-bit build keeps freecell.gp.
# Port32/ABI.md 13fs.
#
##############################################################################
name freecell.app

longname "FreeCell"

type	appl, process, single

class	FreeCellProcessClass

appobj	FreeCellApp

tokenchars "FRCL"
tokenid 0

library	geos
library	ui
library cards
library sound
library ansic

resource AppResource	ui-object
resource TableResource	ui-object
resource Interface	ui-object

export FreeCellClass
