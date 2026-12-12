#
# string32.gp -- the parameters of string.geo in C (string.goc); the 16-bit
# build keeps string.gp
#
name string.lib
type appl, process, single
longname "String Art"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class StringProcessClass
appobj StringApp
export StringApplicationClass
resource AppResource object
