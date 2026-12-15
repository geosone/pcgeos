##############################################################################
#
# iconed32.gp -- the parameters of iconed.gp for gpgeode (Port32/ABI.md): the entries
# have the C names, in the order of iconed.gp.  The 16-bit build keeps iconed.gp.
#
##############################################################################



name        iconed.app
type        appl, process, single


class       IconProcessClass
appobj      IconApp

longname    "Icon Editor"
tokenchars  "ICON"
tokenid     0
usernotes   "Icon Editor - Version 7.0 - English"



library	geos
library	ansic
library	ui
library	impex
library	grobj
library bitmap

library	bmptools
exempt	bmptools

library	rsftool
exempt	rsftool

library	icmtool
exempt	icmtool




resource	AppResource 	ui-object
resource	Interface 	ui-object
resource	MenuResource 	ui-object
resource	Controllers 	ui-object
resource	Controllers2 	ui-object
resource	DialogResource  ui-object
resource	DialogResource2  ui-object
resource	DialogResource3  ui-object
resource	DialogResource4  ui-object
resource	DialogResource5  ui-object
resource	DialogResource6  ui-object
resource	AddISetDialogResource  		ui-object
resource	TokenImportDialogResource	ui-object
resource	PreviewResource		ui-object
resource	ResizeDialogResource	ui-object

resource	ToolOnlyToolNameString 	lmem read-only shared

resource 	IconEditControlToolUI 	ui-object read-only shared
resource	IconBitmapControlToolUI	ui-object read-only shared

resource	DataResource 	lmem read-only shared
resource	MonikerResource	lmem read-only shared
resource	GraphicResource	lmem read-only shared

resource	DocumentUI 	object
resource	DisplayUI 	object shared read-only



export	IconApplicationClass
export	IconDBDocumentClass
export	IconDBViewerClass
export	VisISetClass
export	VisIconClass
export	IconViewerClass
export	FatbitsClass
export	OtherContentClass
export	MousePtrViewClass
export	ToolOnlyControlClass
export	VisListItemClass
export	VisListContentClass
export	CropContentClass
export	VisResizePreviewClass




