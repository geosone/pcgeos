#
# circles32.gp -- the parameters of circles.geo in C (circles.goc); the 16-bit
# build keeps circles.gp
#
name circles.lib
type appl, process
longname "Circles"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class CirclesProcessClass
appobj CirclesApp
export CirclesApplicationClass
resource AppResource object
