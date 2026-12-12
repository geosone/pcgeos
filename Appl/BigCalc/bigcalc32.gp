##############################################################################
#
# bigcalc32.gp -- the Calculator in C (Port32), beside the asm (bigcalc.gp
# for the 16-bit build).  The UI, the strings, the PCF data and the
# monikers come from bigcalcMain.ui (uic -g); the moniker resources are
# LMem blocks.  The libraries the asm took through UseLib (math, parse;
# the text object of vTextC.def) are named here; ansic for the C
# library's routines.  BigCalcClassStructures (the asm's class records)
# has no counterpart: goc puts the classes in the code.  Port32/ABI.md
# 13cf.
#
##############################################################################
name bigcalc.app
longname "Calculator"
tokenchars "BCAL"
tokenid 0
type	appl, process, single, discardable-dgroup
class	BigCalcProcessClass
appobj	BigCalculatorAppObj

# (as bigcalc.gp)
stack	3000
heapspace	2300

library	geos
library	ui
library	text
library	math
library	parse
library	ansic

resource AppResource			object
resource MainInterface			object
resource ExtraResource			object
resource MemoryResource			object
resource CalcResource			object
resource ExtensionResource		object
resource PCFResource			object
resource DescriptionResource		lmem	read-only	shared
resource DataResource			lmem	read-only	shared
resource FixedArgsPCFTemplateResource	object	read-only
resource PCFLineResource		object	read-only
resource VariableArgsPCFTemplateResource object	read-only
resource AppLCMonikerResource		lmem	read-only	shared
resource AppLMMonikerResource		lmem	read-only	shared
resource AppSCMonikerResource		lmem	read-only	shared
resource AppSMMonikerResource		lmem	read-only	shared
resource AppYCMonikerResource		lmem	read-only	shared
resource AppYMMonikerResource		lmem	read-only	shared
resource AppSCGAMonikerResource		lmem	read-only	shared
# (the tiny monikers' resources, which bigcalc.gp leaves to their
# defaults)
resource AppTCMonikerResource		lmem	read-only	shared
resource AppTMMonikerResource		lmem	read-only	shared
resource AppTCGAMonikerResource		lmem	read-only	shared

export BigCalcProcessClass
export BigCalcApplicationClass
export PCFHolderClass
export InputFieldClass
export CalcInputFieldClass
export MemoryInputFieldClass
export PaperRollClass
export CustBoxClass
export CalcEngineClass
export RPNEngineClass
export InfixEngineClass
export PreCannedFunctionClass
export PCFChooserClass
export FixedArgsPCFClass
export VariableArgsPCFClass
export FAPCFInputFieldClass
export VAPCFInputFieldClass
export PCFResultDisplayClass
export VAItemGroupClass
export VAItemClass
export SetExchangeRateClass
export CalcTriggerClass
export CalcBooleanClass
export CalcWorksheetListClass
