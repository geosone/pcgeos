##############################################################################
#
# bindery32.gp -- Studio (bindery.app, "Bindery"), the desktop publishing
# program, in C (Port32), beside the asm (bindery.gp for the 16-bit build).
# The build is bindery.gp's.  The UI, the monikers and the document's UI
# templates come from UI/uiManager.ui (StudioApp's resources, the strings
# and object templates of Document/documentManager.ui, uic -g); MapBlockTemp
# and the element templates from Document/documentData.goc (uic -g cannot
# write them).  The moniker resources are LMem blocks.  The code resources
# of bindery.gp have no entry: the C code is the module's.  The
# application's classes are exported as in bindery.gp (the state file and
# the documents name them).  ssmeta, convert and compress stay noload as in
# bindery.gp.  Port32/ABI.md 13hm (GeoWrite, the model: 13bt, GeoDraw).
#
##############################################################################
name bindery.app
longname "Bindery"
tokenchars "ST00"
tokenid 0
usernotes ""

stack 4000
heapspace 36393
type	appl, process, single

class	StudioProcessClass
appobj	StudioApp

exempt text
exempt hyprlnk
exempt hotspot

library	geos
library	ui
library text
library grobj
library ruler
library bitmap
library hyprlnk
library hotspot
# (Port32 imports by name, from the library named: bindery.gp reaches
# SplinePointControlClass and StyleSheetOpenFileForImport through the
# libraries it names; here they are named)
library spline
library styles
library	spool
library impex
library spell
library ssmeta  noload
library convert noload
library compress noload
# (bindery.gp does not name it: the mem/str routines of the C code)
library ansic

resource AppLCMonikerResource lmem read-only shared
resource AppSCMonikerResource lmem read-only shared
resource AppTCMonikerResource lmem read-only shared
resource AppTMMonikerResource lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared
resource ApplicationUI ui-object
resource PrimaryUI ui-object
resource GraphicToolsUI ui-object
resource GraphicBarUI ui-object
resource FunctionBarUI ui-object
resource StyleBarUI ui-object
resource FileMenuUI ui-object
resource EditMenuUI ui-object
resource ViewMenuUI ui-object
resource OptionsMenuUI ui-object
resource LayoutMenuUI ui-object
resource GraphicsMenuUI ui-object
resource ParagraphMenuUI ui-object
resource CharacterMenuUI ui-object
resource PageSetupUI ui-object
resource PrintUI ui-object
resource LayoutDialogUI ui-object
resource UserLevelUI ui-object
resource HelpEditUI ui-object
resource EditDialogUI ui-object
resource PlatformUI ui-object
resource AppDCUI object
resource DisplayTempUI ui-object read-only shared
resource MPDisplayTempUI ui-object read-only shared
resource HelpTempUI ui-object read-only shared
resource DocumentTempUI object read-only shared
resource MasterPageContentUI object read-only shared
resource BodyRulerTempUI object read-only shared
resource ArticleTempUI object read-only shared
resource MasterPageTempUI object read-only shared
resource MapBlockTemp lmem read-only shared
resource CharAttrElementTemp lmem read-only shared
resource ParaAttrElementUSTemp lmem read-only shared
resource ParaAttrElementMetricTemp lmem read-only shared
resource GraphicElementTemp lmem read-only shared
resource TextStyleTemp lmem read-only shared
resource LineAttrElementTemp lmem read-only shared
resource AreaAttrElementTemp lmem read-only shared
resource GraphicStyleTemp lmem read-only shared
resource TypeElementTemp lmem read-only shared
resource NameElementTemp lmem read-only shared
resource StringsUI lmem read-only shared
export FlowRegionClass
export StudioArticleClass
export StudioGrObjBodyClass
export StudioMasterPageGrObjBodyClass
export StudioHdrFtrGuardianClass
export StudioHdrFtrClass
export StudioGrObjAttributeManagerClass
export WrapFrameClass
export StudioGrObjHeadClass
export StudioDocumentGroupClass
export StudioDocumentClass
export StudioApplicationClass
export StudioDisplayClass
export StudioMainDisplayClass
export StudioMasterPageDisplayClass
export StudioMasterPageContentClass
export StudioLocalPageNameControlClass
