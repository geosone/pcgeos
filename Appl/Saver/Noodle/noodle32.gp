#
# noodle32.gp -- the parameters of noodle.geo in C (noodle.goc); the 16-bit
# build keeps noodle.gp
#
name noodle.lib
type appl, process, single
longname "Noodle"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class NoodleProcessClass
appobj NoodleApp
export NoodleApplicationClass
resource AppResource object
