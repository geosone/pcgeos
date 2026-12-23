##############################################################################
#
# sclock32.gp -- sclock.gp for Port32: the clock of the system tray in C
# (sclock.goc after sclock.asm), the UI from sclock.ui (uic -g).  The 16-bit
# build keeps sclock.gp.  ClockClass is exported: the express menu makes the
# clock object from it (CEMCIP_class).  Port32/ABI.md 13fd.
#
##############################################################################
name sclock.app
type appl, process, single

class	ClockProcessClass
appobj 	ClockApp

longname	"SysTray Clock"
tokenchars	"SCLK"
tokenid		0

stack	2000

library geos
library ui
library ansic

resource AppResource	object

export	ClockClass
export	ClockApplicationClass
