#
# lastwords32.gp -- the parameters of lastword.geo in C (lastwords.goc);
# the 16-bit build keeps lastwords.gp
#
name lastword.app
type appl, process, single
longname "Last Words"
tokenchars "SSAV"
tokenid 0
library saver
library ansic
library ui
library geos
class	LWProcessClass
appobj	LWApp
export	LWApplicationClass
resource AppResource ui-object
