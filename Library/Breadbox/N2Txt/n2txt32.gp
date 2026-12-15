##############################################################################
#
# n2txt32.gp -- the parameters of n2txt.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps n2txt.gp.
#
##############################################################################
name n2txt.lib
longname "Number to Text Library"
tokenchars   "bb01"
tokenid 16431
type    library, single
library geos
library ui
library ansic
library text
library math
resource NumberStrings data object

export NumToText
