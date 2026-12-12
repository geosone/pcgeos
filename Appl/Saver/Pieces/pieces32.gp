#
# pieces32.gp -- the parameters of pieces.geo in C (pieces.goc); the 16-bit
# build keeps pieces.gp
#
name pieces.lib
type appl, process
longname "Pieces"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class PiecesProcessClass
appobj PiecesApp
export PiecesApplicationClass
resource AppResource object
