##############################################################################
#
# calc32.gp -- the parameters of the Calculator on Port32 (calc.gp's; the
# 16-bit build keeps calc.gp)
#
##############################################################################
name calc.app
longname "Calculator"
tokenchars "CALc"
tokenid 0
type	appl, process
class	CalcClass
appobj	Calculator

stack	3000

library	geos
library	ui
library	ansic

resource AppResource	ui-object
resource Interface	ui-object
resource Infix		ui-object
resource RPN		ui-object
resource Preferences	ui-object

export	CalcEngineClass
export 	CalcDisplayClass
export 	CalcDataTriggerClass
export	CalcBogusInteractionClass
export	CalcBogusPrimaryClass
