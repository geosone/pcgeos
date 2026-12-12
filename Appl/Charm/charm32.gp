##############################################################################
#
# charm32.gp -- the Character Map (Port32), beside charm.gp for the 16-bit
# build.  The application is C already; the resources and the exported
# classes are charm.gp's.  Port32/ABI.md 13cg.
#
##############################################################################
name     charm.app
longname "Character Map"
type   appl, process, single
class  CMProcessClass
appobj CMApplication
tokenchars "CHRm"
tokenid    16426
heapspace 3773
library geos
library ui
library text
library ansic
resource Application        ui-object
resource Interface          ui-object
resource Content            object
resource AppMonikerResource lmem read-only shared
resource DataResource lmem read-only shared
export CMMapClass
export CMRowClass
export CMTextClass
export CMGenPrimaryClass
usernotes "Character Map - Get quick access to all characters of a font.\rFreeGEOS version 6"
