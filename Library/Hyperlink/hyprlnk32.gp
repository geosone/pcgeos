# hyprlnk32.gp -- the hyperlink library (hyprlnk.lib) in C
# (Port32/ABI.md 13fr): the parameters of hyprlnk.gp for gpgeode.  The
# 16-bit build keeps hyprlnk.gp.  The classes' structures are the
# goc's.

name hyprlnk.lib

library	geos
library	ui
library	text
library	ansic

type	library, single

longname	"Hyperlink Library"
tokenchars	"HYPR"
tokenid		0

nosort

resource HyperlinkControlUI		ui-object read-only shared
resource HyperlinkControlStrings	lmem read-only shared
resource PageNameControlUI		ui-object read-only shared
resource PageNameControlToolUI		ui-object read-only shared
resource Strings			lmem read-only shared

export HyperlinkControlClass
export PageNameControlClass
