# eyes32.gp -- the screen saver Eyes for gpgeode (Port32); the 16-bit build
# has no eyes.gp.
name eyes.lib
type appl, process, single
longname "Eyes"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class EyesProcessClass
appobj EyesApp
export EyesApplicationClass
