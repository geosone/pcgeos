#
# dribble32.gp -- the parameters of dribble.geo in C (dribble.goc); the 16-bit
# build keeps dribble.gp
#
name dribble.lib
type appl, process, single
longname "Dribble"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class DribbleProcessClass
appobj DribbleApp
export DribbleApplicationClass
resource AppResource object
