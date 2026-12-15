# palette32.gp -- the Palette screen saver for gpgeode (Port32).
name palette.lib
type appl, process, single
longname "Palette Basher"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class PaletteProcessClass
appobj PaletteApp
export PaletteApplicationClass
