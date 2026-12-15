# spotlight32.gp -- the screen saver Spotlight for gpgeode (Port32).
name spotlight.lib
type appl, process, single
longname "Spotlight"
tokenchars "SSAV"
tokenid 0
library saver
library ui
library geos
class SpotlightProcessClass
appobj SpotlightApp
export SpotlightApplicationClass
