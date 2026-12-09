##############################################################################
#
# geocalc32.gp -- GeoCalc, the spreadsheet application, in C (Port32),
# beside the asm (geocalc.gp for the 16-bit build).  The build is
# geocalc.gp's without GPC, SUPER_IMPEX, Jedi and Nike (as local.mk):
# no GeoCalcDocCtrlClass, no ExtraSaveAsUI.  The UI, the strings and the
# monikers come from UI/uiMain.ui (uic -g); the moniker resources are
# LMem blocks (the asm declared them ui-object).  The application's
# classes are exported as in geocalc.gp (the state file names them).
# Port32/ABI.md 13br.
#
##############################################################################
name geocalc.app
longname "GeoCalc"
tokenchars "GCAL"
tokenid 0

type	appl, process

class	GeoCalcProcessClass
appobj	GCAppObj

# (as geocalc.gp: the asm's large buffers on the stack)
stack	7512
heapspace	53k

library	geos
library	ui
library	spool
library	cell
library	parse
library	math
library	ssheet
library	ruler
library	text
library	impex
library	spline
library	grobj
library	chart
library	bitmap

resource AppLCMonikerResource		lmem read-only shared
resource AppLMMonikerResource		lmem read-only shared
resource AppSCMonikerResource		lmem read-only shared
resource AppSMMonikerResource		lmem read-only shared
resource AppYCMonikerResource		lmem read-only shared
resource AppYMMonikerResource		lmem read-only shared
resource AppSCGAMonikerResource		lmem read-only shared
resource AppTCMonikerResource		lmem read-only shared
resource AppTMMonikerResource		lmem read-only shared
resource AppTCGAMonikerResource		lmem read-only shared

resource Interface			ui-object
resource ApplicationUI			ui-object
resource DocumentUI			object

resource MenuUI				ui-object
resource EditUI				ui-object
resource AttrsUI			ui-object
resource ChartUI			ui-object
resource ParaMenuUI			ui-object
resource ChooseUI			ui-object
resource CellSizeUI			ui-object

resource GraphicUI			ui-object
resource PrintUI			ui-object
resource PrimaryUI			ui-object

resource DisplayUI			ui-object read-only shared
resource ContentUI			object read-only shared

resource TextObjectPrintUI		object

resource UserLevelUI			ui-object
resource OptionsMenuUI			ui-object

resource FunctionBarUI			ui-object
resource StyleBarUI			ui-object
resource GraphicBarUI			ui-object
resource GrObjToolUI			ui-object

# (the grobj body's template: relocated when the block is read from the
# document)
resource GrObjBodyUI			object

resource StringsUI			lmem read-only shared

export GeoCalcDisplayClass
export GeoCalcDocumentClass
export GeoCalcContentClass
export GeoCalcSpreadsheetClass
export GeoCalcViewClass
export GeoCalcGrObjHeadClass
export GeoCalcSSEditBarControlClass
export GeoCalcApplicationClass
export GeoCalcDisplayGroupClass
