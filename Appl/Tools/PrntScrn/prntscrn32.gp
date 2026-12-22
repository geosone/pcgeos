# prntscrn32.gp -- "Print to Screen" in C (Port32), beside the asm
# (prntscrn.gp for the 16-bit build).  The UI and the strings come from
# prntscrn.ui (uic -g).  Port32/ABI.md 13en.
name prntscrn.app
longname "Print to Screen"
tokenchars "PRSC"
tokenid 0
type	appl, process, single
stack	2000
class	PrntScrnProcessClass
appobj	PrntScrnApp

library	geos
library	ui
library	spool
library	ansic

resource AppResource ui-object
resource Interface ui-object
resource Strings lmem read-only shared

export PrntScrnProcessClass
