# logo32.gp -- the Logo screen saver for gpgeode (Port32).
name logosavr.lib
longname "Logo"
tokenchars "SSAV"
tokenid 0
type	appl, process, single
stack	2000
class	LogoProcessClass
appobj	LogoApp
library	ui
library saver
library geos
resource AppResource		object
export LogoProcessClass
export LogoApplicationClass
