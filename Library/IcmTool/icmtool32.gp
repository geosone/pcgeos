##############################################################################
#
# icmtool32.gp -- the parameters of icmtool.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of icmtool.gp.  The 16-bit build keeps icmtool.gp.
#
##############################################################################

name            icmtool.lib
longname        "IconEd and more Tool Library"
tokenchars      "IMTl"
tokenid         16480
usernotes	"International version 1.0.1\rMade by RABE-Soft 10/2026"

type            library, single


library         geos
library         ansic
library 	ui


resource	DataResource 	lmem read-only shared


export	WordValueClass
export	SmartTextClass
export	SeparationLineClass
export	PaletteColorItemGroupClass


export	ITDrawFullPalette
export	ITPaletteIndexFromMousePos

export	ITGetHSV8BitFromColor
export	ITGetColorFromHSV8Bit

export	ITWriteIconAsm
export	ITWriteIconGOC
export	ITWritePtrAsm
export	ITWritePtrGOC

