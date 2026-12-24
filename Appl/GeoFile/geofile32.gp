name geofile.app
longname "GeoFile"
type	appl, process
class	GeoFileProcessClass
stack	14512
heapspace	40200
appobj	GeoFileApp
tokenchars "GFIL"
tokenid 0
library	geos
library	ui
library grobj
library spool
library parse
library cell
library ruler
library spline
library math
library	ssheet
library	text
library	ansic
library bitmap
library ffile
library	impex
resource ApplicationUI ui-object
resource Interface ui-object
resource FileEditViewMenuUI ui-object
resource MenuUI ui-object
resource ToolUI ui-object
resource FieldNavigationOrderUI ui-object
resource RecordSizeUI ui-object
resource QuickSortUI ui-object
resource AdvancedSortUI ui-object
resource DocumentResource object
resource TemplateUI object read-only shared
resource DisplayResource ui-object read-only shared
resource GrObjAttrManager object read-only shared
resource GrObjBody object read-only shared
resource Head object
resource AppIconAreaCMonikerResource lmem read-only shared
resource AppIconAreaAsmMonikerResource lmem read-only shared
resource AppIconAreaRNOCMonikerResource lmem read-only shared
resource APPLCMONIKERRESOURCE lmem read-only shared
resource APPLMMONIKERRESOURCE lmem read-only shared
resource APPYCMONIKERRESOURCE lmem read-only shared
resource APPYMMONIKERRESOURCE lmem read-only shared
resource APPSCMONIKERRESOURCE lmem read-only shared
resource APPSMMONIKERRESOURCE lmem read-only shared
resource APPSCGAMONIKERRESOURCE lmem read-only shared
resource ModifyInterface ui-object
resource ModifyMenuUI ui-object
resource MarkMenuUI ui-object
resource ControlStrings shared, lmem, read-only
resource MarkInterface	ui-object
resource OptionsMenuUI	ui-object
resource UserLevelUI	ui-object
resource LayoutInterface ui-object
resource LayoutMenuUI	ui-object
resource ChooseLayoutDialogUI	ui-object
resource EditLayoutNotesInteractionUI	ui-object
resource RenameLayoutDialogUI	ui-object
resource RecordNavigationOrderBoxUI ui-object
resource MarkOptionsDialogUI	ui-object
resource QuickMarkDialogUI	ui-object
export	GeoFileDocumentClass
export	GeoFileDocControlClass
export	GeoFileFlatFileClass
export	GeoFileApplicationClass
export	TitledGenItemClass
export	GeoFileFieldOrganizerClass
