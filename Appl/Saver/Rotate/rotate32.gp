# rotate32.gp -- the Rotate screen saver for gpgeode (Port32).
name rotate.lib
type appl, process, single
longname "Rotate"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class RotateProcessClass
appobj RotateApp
export RotateApplicationClass
