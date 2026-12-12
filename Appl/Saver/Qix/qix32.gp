#
# qix32.gp -- the parameters of qix.geo in C (qix.goc); the 16-bit
# build keeps qix.gp
#
name qix.lib
type appl, process, single
longname "Qix"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class QixProcessClass
appobj QixApp
heapspace 1000
export QixApplicationClass
resource AppResource object
