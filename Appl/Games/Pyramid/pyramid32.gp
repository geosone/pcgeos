##############################################################################
#
# pyramid32.gp -- Pyramid in C (Port32), beside the asm (pyramid.gp for the
# 16-bit build).  The UI and the monikers come from pyramid.ui (uic -g).
# Port32/ABI.md 13cp.
#
##############################################################################
name pyramid.app
longname "Pyramid"
type	appl, process, single
class	PyramidProcessClass
appobj	PyramidApp
# (as pyramid.gp)
heapspace 3832
tokenchars "PYR!"
tokenid 0
library	geos
library	ui
library	cards
library	ansic
resource AppResource ui-object
resource StuffResource object
resource Interface ui-object
resource AppMonikerResource ui-object read-only shared
export PyramidClass
export PyramidDeckClass
