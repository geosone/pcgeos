##############################################################################
#
# banner32.gp -- GeoBanner in C (Port32), beside the asm (banner.gp for
# the 16-bit build).  The UI, the strings and the monikers come from
# banner.ui (uic -g); the moniker resource is an LMem block.  ansic for
# the C library's routines; text for the text object's messages the asm
# took through UseLib.  Port32/ABI.md 13cj.
#
##############################################################################
name banner.app
longname "GeoBanner"
tokenchars "GBNR"
tokenid 0
type	appl, process, single
class	BannerProcessClass
appobj	BannerApp

library	geos
library	ui
library	text
library	spool
library	ansic

resource Interface ui-object
resource Menus ui-object
resource PrintUI ui-object
resource AppResource ui-object
resource BannerStrings lmem read-only shared
resource MonikerResource lmem read-only shared

export BannerClass
export BannerGenViewClass
export BannerTextClass
export BannerPrimaryClass
