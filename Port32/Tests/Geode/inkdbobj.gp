##############################################################################
#
# inkdbobj.gp -- a process geode for the library.pen.inkdb test
# (Port32/Tests): the ink database of the pen library in a VM file.
#
##############################################################################
name     inkdbobj.app
longname "Ink DB Test Process"
tokenchars "IDBT"
tokenid    0
type   process, single
class  IDProcessClass
library geos
library ui
library pen
library text
resource IDObjects object
export idState
export IDStep
