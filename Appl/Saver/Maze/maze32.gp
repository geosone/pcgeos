#
# maze32.gp -- the parameters of maze.geo in C (maze.goc); the 16-bit
# build keeps maze.gp
#
name maze.lib
type appl, process, single
longname "Maze"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class MazeProcessClass
appobj MazeApp
export MazeApplicationClass
resource AppResource object
