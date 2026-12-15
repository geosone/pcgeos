##############################################################################
#
# arabtool32.gp -- the parameters of arabtool.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps arabtool.gp.
#
##############################################################################
name            arabtool.lib
longname        "Arabic Tools Library"
tokenchars      "ArTo"
tokenid         16431
type            library, single
library         geos
library		text

export ArabicSearchReplaceControlClass
