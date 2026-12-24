# navigate32.gp -- the navigation library (navigate.lib) in C
# (Port32/ABI.md 13fm): the parameters of navigate.gp for gpgeode.  The
# 16-bit build keeps navigate.gp.  The classes' structures are the
# goc's.

name navigate.lib

library	geos
library	ui
library	ansic

type	library, single

longname	"Navigation Library"
tokenchars	"NAVL"
tokenid		0

nosort

resource NavigateTemplate		read-only shared ui-object
resource NavigateStrings		lmem read-only shared
resource NavigateToolUI			ui-object read-only shared
resource NavigateUI			ui-object read-only shared
resource NavigateTCMonikerResource	lmem read-only shared
resource NavigateTMMonikerResource	lmem read-only shared

export NavigateControlClass
