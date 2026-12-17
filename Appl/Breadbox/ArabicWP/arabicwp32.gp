##############################################################################
#
# arabicwp32.gp -- Arabic Writer (a fork of GeoWrite) in C (Port32): the sources of Appl/GeoWrite built with ARABIC_WP (see CMakeLists.txt), and write32.gp's parameters with the name, the tokens and the libraries of arabicwp.gp: no spell, with arabtool.  The original write32.gp text follows.
# asm (write.gp for the 16-bit build).  The build is write.gp's with
# local.mk's INDEX_NUMBERS and ENABLE_CALC_MARGINS_KEY; no fax (so no
# mailbox), no DO_PIZZA, GPC, BATCH_RTF or SUPER_IMPEX entries, no XIP
# table.  The UI, the monikers and the document's UI templates come from
# UI/uiManager.ui, StringsUI and the object templates of the document
# (BodyRulerTempUI, ArticleTempUI, MasterPageTempUI) from
# Document/documentManager.ui (uic -g); MapBlockTemp and the element
# templates from Document/documentData.goc (uic -g cannot write them).
# The moniker resources are LMem blocks.  The code resources of write.gp
# (GeoWriteClassStructures, WriteCommonCode) have no entry: the C code
# is the module's.  The application's classes are exported as in
# write.gp (the state file and the documents name them).  ssmeta,
# convert and compress stay noload as in write.gp (merging, 1.X
# documents, help files load them).  Port32/ABI.md 13bt (GeoDraw, the
# model).
#
##############################################################################
name arabicwp.app
longname "Arabic Writer"
tokenchars "aWP1"
tokenid 16431
usernotes ""

# (write.gp has none: the asm's default; GeoDraw's 3000 for the C
# locals, WritePrintLocals among them)
stack 3000
heapspace 30807
type	appl, process

class	WriteProcessClass
appobj	WriteApp

library	geos
library	ui
library text
library grobj
library ruler
library bitmap
library spool
library impex
library arabtool
library styles
library spline
library color
library ssmeta  noload
library convert noload
library compress noload
# (write.gp does not name it: the mem/str routines of the C code)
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
resource ApplicationUI			ui-object
resource PrimaryUI			ui-object
resource GraphicToolsUI			ui-object
resource GraphicBarUI			ui-object
resource FunctionBarUI			ui-object
resource StyleBarUI			ui-object
resource FileMenuUI			ui-object
resource EditMenuUI			ui-object
resource ViewMenuUI			ui-object
resource OptionsMenuUI			ui-object
resource LayoutMenuUI			ui-object
resource GraphicsMenuUI			ui-object
resource ParagraphMenuUI		ui-object
resource CharacterMenuUI		ui-object
resource PageSetupUI			ui-object
resource PrintUI			ui-object
resource LayoutDialogUI			ui-object
resource UserLevelUI			ui-object
# (write.gp names PrintUI twice)
resource HelpEditUI			ui-object
resource EditDialogUI			ui-object
resource AppDCUI			object
resource DisplayTempUI			ui-object read-only shared
resource MPDisplayTempUI		ui-object read-only shared
resource TemplateWizardUI		ui-object read-only shared
resource DocumentTempUI			object read-only shared
resource MasterPageContentUI		object read-only shared
resource BodyRulerTempUI		object read-only shared
resource ArticleTempUI			object read-only shared
resource MasterPageTempUI		object read-only shared
resource MapBlockTemp			lmem read-only shared
resource CharAttrElementTemp		lmem read-only shared
resource CharAttrElementTVTemp		lmem read-only shared
resource ParaAttrElementUSTemp		lmem read-only shared
resource ParaAttrElementMetricTemp	lmem read-only shared
resource GraphicElementTemp		lmem read-only shared
resource TextStyleTemp			lmem read-only shared
resource LineAttrElementTemp		lmem read-only shared
resource AreaAttrElementTemp		lmem read-only shared
resource GraphicStyleTemp		lmem read-only shared
resource TypeElementTemp		lmem read-only shared
resource NameElementTemp		lmem read-only shared
resource StringsUI			lmem read-only shared
resource WizardHeaderUI			lmem read-only shared

export	FlowRegionClass
export	WriteArticleClass
export	WriteGrObjBodyClass
export	WriteMasterPageGrObjBodyClass
export	WriteHdrFtrGuardianClass
export	WriteHdrFtrClass
export	WriteGrObjAttributeManagerClass
export	WrapFrameClass
export	WriteGrObjHeadClass
export	WriteDocumentClass
export	WriteApplicationClass
export	WriteDisplayClass
export	WriteMainDisplayClass
export	WriteMasterPageDisplayClass
export	WriteMasterPageContentClass
export	WriteDocumentCtrlClass
export	WriteTemplateWizardClass
export	WriteTemplateImageClass
export	WriteTemplateFieldTextClass
