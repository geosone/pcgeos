#
# fades32.gp -- the parameters of fades.geo in C (fades.goc); the 16-bit
# build keeps fades.gp
#
name fades.lib
type appl, process, single
longname "Fades & Wipes"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class FadesProcessClass
appobj FadesApp
export FadesApplicationClass
resource AppResource object
