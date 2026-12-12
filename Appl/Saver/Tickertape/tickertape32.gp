#
# tickertape32.gp -- the parameters of tickertape.geo in C (tickertape.goc); the 16-bit
# build keeps tickertape.gp
#
name tickertape.lib
type appl, process
longname "Ticker Tape"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class	TickertapeProcessClass
appobj	TickertapeApp
export	TickertapeApplicationClass
resource AppResource object
