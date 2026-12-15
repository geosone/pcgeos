##############################################################################
#
# bounce32.gp -- the parameters of Bounce on Port32 (bounce.gp's; the 16-bit
# build keeps bounce.gp)
#
##############################################################################
name bounce.app
longname "Bounce"
type	appl, process
stack 3000
class	BounceProcessClass
appobj	BounceApp
tokenchars "BONC"
tokenid 0

library	geos
library	ui

resource AppResource object
resource Interface object
