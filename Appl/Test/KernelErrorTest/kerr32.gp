#
# kerr32.gp -- the parameters of the Kernel Error Tester in C (kerr.goc);
# the 16-bit build keeps kerr.gp
#
name kerr.app
longname "Kernel Error Tester"
type	appl, process, single
class	kerr_ProcessClass
appobj	MyApp
tokenchars "KERR"
tokenid 0

library	geos
library	ui
library ansic

resource Interface object
