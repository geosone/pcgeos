##############################################################################
#
# svglib32.gp -- the SVG library (svglib.lib) in C (Port32/ABI.md): the
# parameters of svglib.gp for gpgeode.  The 16-bit build keeps svglib.gp,
# whose entries are the Pascal names (SVGIMPORT ...); here they have the C
# names, in the order of svglib.gp.
#
##############################################################################
name svglib.lib
longname "SVG Library"
tokenchars "SVGL"
tokenid 0
type	library, single

library	geos
library	ansic

resource SvgNamedColorRes lmem read-only shared

export	SvgImport
export	SvgExport
export	SvgCheckHeader
