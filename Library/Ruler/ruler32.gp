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

export VisRulerClass
export RulerContentClass
export RulerViewClass

export	RulerScaleDocToWinCoords
export	RulerScaleWinToDocCoords
