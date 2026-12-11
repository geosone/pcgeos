##############################################################################
#
# tedit32.gp -- the Text File Editor in C (Port32), beside the asm
# (tedit.gp for the 16-bit build).  The build is tedit.gp's without
# _FAX_SUPPORT (prodFeatures: FAX_SUPPORT FALSE): no mailbox, no
# TEMailboxPrintControlClass.  The UI, the strings and the monikers come
# from tedit.ui (uic -g); the moniker resources are LMem blocks.  The
# libraries the asm took through UseLib (text, spool, spell) are named
# here; ansic for the C library's routines.  Port32/ABI.md 13cd.
#
##############################################################################
name tedit.app
longname "Text File Editor"
type	appl, process
class	TEProcessClass
appobj	TEApp
tokenchars "TeEd"
tokenid 0

# (as tedit.gp)
heapspace	18785
stack 5000

library	geos
library	ui
library	text
library	spool
library	spell
library	ansic

resource AppLCMonikerResource lmem read-only shared
resource AppLMMonikerResource lmem read-only shared
resource AppSCMonikerResource lmem read-only shared
resource AppSMMonikerResource lmem read-only shared
resource AppYCMonikerResource lmem read-only shared
resource AppYMMonikerResource lmem read-only shared
resource AppSCGAMonikerResource lmem read-only shared

resource AppResource object
resource Interface object
resource DisplayUI object
resource DocumentUI object
resource StringsUI lmem read-only shared
export TEDocumentClass
export TELargeTextClass
