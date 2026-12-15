##############################################################################
#
# ps2pdf32.gp -- the parameters of ps2pdf.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps ps2pdf.gp.
#
##############################################################################
name ps2pdf.lib
longname "PS to PDF Library"
tokenchars   "bb01"
tokenid 16431
type    library, single
library geos
library ui
library ansic
library text
resource Strings data object

export ConvertToPDF
