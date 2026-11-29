#
# The color library (color.lib) in C, beside the asm (color.gp for the
# 16-bit build).
#
name color.lib

library geos
library ui

type	library, single

longname	"Color Library"
tokenchars	"COLL"
tokenid		0

resource ColorSelectorUI ui-object read-only shared
resource ColorSelectorToolboxUI ui-object read-only shared
resource ColorMonikers lmem data read-only shared
resource ControlStrings lmem read-only shared

export ColorSelectorClass

export Color256SelectorClass
export ColorSampleClass
export ColorBarClass
export ColorOtherDialogClass
export CustomColorClass
export ColorValueClass
