##############################################################################
#
# draw32.gp -- GeoDraw, the drawing application, in C (Port32), beside
# the asm (draw.gp for the 16-bit build).  The build is draw.gp's with
# local.mk's BITMAP_EDITING.  The UI, the strings and the monikers come
# from UI/uiManager.ui, the document group, the body, attribute manager
# and ruler templates and the head from Document/documentManager.ui
# (uic -g); the moniker resources are LMem blocks.  The application's
# classes are exported as in draw.gp (the state file and the documents
# name them).  convert (the 1.X conversion) is not imported: the asm
# loads it by its path (GeodeUseLibrary) when a 1.X document is opened.
# Port32/ABI.md 13bt.
#
##############################################################################
name draw.app
longname "GeoDraw"
tokenchars "DP00"
tokenid 0

stack 3000
type	appl, process

class	DrawProcessClass
appobj	DrawApp

library	geos
library	ui
library grobj
library spool
library ruler
library bitmap
library spline
library text
library spell
# (draw.gp does not name it; DrawImportControlClass and
# DrawExportControlClass are ImportControlClass and ExportControlClass)
library impex
# (draw.gp does not name them either: StyleSheetOpenFileForImport of
# MSG_GEN_DOCUMENT_IMPORT_STYLES, the mem/str routines of the C code)
library styles
library ansic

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
resource WizardHeaderUI			lmem read-only shared
resource StringsUI			lmem read-only shared

resource Interface			ui-object
resource FileMenuUI			ui-object
resource EditMenuUI			ui-object
resource OptionsMenuUI			ui-object
resource GeometryMenuUI			ui-object
resource AttributeMenuUI		ui-object
resource PolylineMenuUI			ui-object
resource TextMenuUI			ui-object
resource UserLevelUI			ui-object
resource ToolBarsUI			ui-object
resource DrawAppResource		ui-object
resource DrawDocumentGroupRes		object
resource DrawDocumentRulerContentResTemp read-only shared object
resource DrawMainResTemp		read-only shared ui-object
resource DrawBodyRulerGOAMResTemp	read-only shared object
resource TemplateWizardUI		read-only shared ui-object
resource DrawHeadRes			object

export	DrawGrObjBodyClass
export	DrawApplicationClass
export	DrawDocumentClass
export	DrawDisplayClass
export	SubclassedDuplicateControlClass
export	SubclassedPasteInsideControlClass
export	DrawImportControlClass
export	DrawExportControlClass
export	DrawTemplateWizardClass
export	DrawTemplateImageClass
export	DrawTemplateFieldTextClass
export	DrawGenDocumentControlClass
