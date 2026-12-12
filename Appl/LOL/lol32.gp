##############################################################################
#
# lol32.gp -- the Lights Out Launcher (lol.geo) in C (Port32/ABI.md
# 13co): the parameters of lol.gp for gpgeode.  The 16-bit build keeps
# lol.gp.
#
##############################################################################
name lol.hack
type appl, process, single

heapspace 50

longname "Lights Out Launcher"
tokenchars	"LOL "
tokenid		0
class	LOLProcessClass
appobj	LOLApp
library geos
library ui
library saver
# (Port32: the C library of the port; ABI.md section 13bf)
library	ansic

resource AppResource object
