##############################################################################
#
# conview32.gp -- the book reader library (conview.lib) in C
# (Port32/ABI.md 13dx): the parameters of conview.gp for gpgeode.  The
# 16-bit build keeps conview.gp.  The resources are those of the objects
# and strings the C code has by now; the classes' structures are the
# goc's.
#
##############################################################################
name conview.lib

library	geos
library	ui
library	text
library	ansic

type	library, single

longname	"Book Reader Library"
tokenchars	"BKRL"
tokenid		0

nosort

resource ContentTemplate		read-only shared object
resource BookFileSelectorTemplate	read-only shared ui-object
resource ContentStrings		read-only shared lmem
resource ContextStrings		lmem read-only shared
resource ContextToolUI		ui-object read-only shared

export ContentGenViewClass
export ContentDocClass
export ContentTextClass
export ContentNavControlClass
export ContentFindControlClass
export ContentSendControlClass
export ContextControlClass

incminor ProtoNewForJedi
