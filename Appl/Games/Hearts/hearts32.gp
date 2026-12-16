##############################################################################
#
# hearts32.gp -- Hearts in C (Port32), beside the asm (hearts.gp for the
# 16-bit build).  The UI and the monikers come from hearts.ui (uic -g).
# Port32/ABI.md 13dd.
#
##############################################################################
name hearts.app
longname "Hearts"
type	appl, process, single
heapspace 4500
class	HeartsGenProcessClass
appobj	HeartsApp
tokenchars "HRTS"
tokenid 0
library	geos
library	ui
library	sound
library	wav
library	cards
library	ansic
resource AppResource ui-object
resource StuffResource ui-object
resource Interface ui-object
resource StringResource lmem shared read-only
resource AppMonikerResource lmem read-only shared
export HeartsGameClass
export HeartsDeckClass
export HeartsHandClass
export HeartsApplicationClass
