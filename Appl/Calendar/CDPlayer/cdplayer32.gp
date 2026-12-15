##############################################################################
#
# cdplayer32.gp -- the CD Player in C (Port32), beside the asm (cdplayer.gp
# for the 16-bit build).  The UI and the monikers come from cdplayer.ui
# (uic -g).  Port32/ABI.md 13cz.
#
##############################################################################
name cdplay.app
longname "CD Player"
type	appl, process, single
class	CDProcessClass
appobj	CDApp
tokenchars "CDR0"
tokenid 0
library	geos
library	ui
library	cdrom
resource AppLCMonikerResource ui-object read-only shared
resource AppLMMonikerResource ui-object read-only shared
resource AppSCMonikerResource ui-object read-only shared
resource AppSMMonikerResource ui-object read-only shared
resource AppLCGAMonikerResource ui-object read-only shared
resource AppSCGAMonikerResource ui-object read-only shared
resource AppResource ui-object
resource Interface ui-object
resource Strings lmem read-only shared
