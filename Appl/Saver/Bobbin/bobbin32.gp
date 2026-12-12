#
# bobbin32.gp -- the parameters of bobbin.geo in C (bobbin.goc); the 16-bit
# build keeps bobbin.gp
#
name bobbin.lib
type appl, process
longname "Bobbin"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class	BobbinProcessClass
appobj	BobbinApp
export	BobbinApplicationClass
resource AppResource object
