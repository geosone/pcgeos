#
# The ruler library (ruler.lib) in C, beside the asm (ruler.gp for the
# 16-bit build).
#
name ruler.lib

library geos
library ui

type	library, single

longname	"Ruler Library"
tokenchars	"RULE"
tokenid		0

resource RulerTypeControlUI		ui-object read-only shared
resource ControlStrings 		lmem read-only shared
resource GuideCreateControlUI		ui-object read-only shared
resource RulerGuideControlUI		ui-object read-only shared
resource RulerGridControlUI		ui-object read-only shared
resource RulerShowControlUI		ui-object read-only shared

export VisRulerClass
export RulerContentClass
export RulerViewClass
export RulerTypeControlClass
export GuideCreateControlClass
export RulerGuideControlClass
export RulerGridControlClass
export RulerShowControlClass

export	RulerScaleDocToWinCoords
export	RulerScaleWinToDocCoords
