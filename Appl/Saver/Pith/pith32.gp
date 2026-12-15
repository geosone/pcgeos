# pith32.gp -- the screen saver Pith for gpgeode (Port32).
name pith.lib
type appl, process, single
longname "Pith & Moan"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
library text
class PithProcessClass
appobj PithApp
export PithApplicationClass
resource TextObjectPrintUI ui-object
