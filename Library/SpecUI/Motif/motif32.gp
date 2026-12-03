##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	Motif specific UI
# FILE:		motif32.gp
#
# DESCRIPTION:	The parameters of motif.geo in C (Port32).  The 16-bit
#		build keeps motif.gp.  The UI calls the first exports by
#		number (SpecificUIRoutine, CInclude/Internal/specUI.h), so
#		they keep motif.gp's order; a routine not ported yet is
#		skipped (its entry is empty: the generic object of that
#		type cannot be built yet).
#
##############################################################################
name motif.spui
type	library, single
entry	LibraryEntry
library	geos
library	ui
library	text
longname	"Motif \xa8 Specific UI"
tokenchars	"SPUI"
tokenid		0

resource PointerImages lmem read-only shared
resource StandardMonikers lmem read-only shared
resource ResizeRegions lmem read-only shared
resource StandardWindowMenuResource read-only shared object
resource DisplayWindowMenuResource read-only shared object
resource AppSCMonikerResource read-only shared lmem
resource AppSMMonikerResource read-only shared lmem
resource AppSCGAMonikerResource read-only shared lmem
resource AppSCMonikerDialogResource read-only shared lmem
resource AppSMMonikerDialogResource read-only shared lmem
resource AppSCGAMonikerDialogResource read-only shared lmem
resource AppYMMonikerDialogResource read-only shared lmem
resource StandardDialogUI read-only shared object
resource FileSelectorUI read-only shared object
resource StringsUI lmem read-only shared
resource OLDocumentControlUI read-only shared object
resource OLDocumentControlToolboxUI read-only shared object
resource ControlStrings lmem read-only shared
resource AppTCMonikerResource read-only shared lmem
resource AppTMMonikerResource read-only shared lmem
resource AppTCGAMonikerResource read-only shared lmem
resource DrawBitmapOptrSCResource read-only shared lmem
resource DrawBitmapOptrSMResource read-only shared lmem
resource DrawBitmapOptrSCGAResource read-only shared lmem
resource ExpressMenuResource ui-object shared

#
# Export routines called by UI, by offset (*must* be first)
#
export OLBuildTrigger
export OLBuildDisplay
export OLBuildApplication
export OLBuildField
export OLBuildScreen
export OLBuildSystem
export OLBuildPane
export OLBuildInteraction
export OLBuildGlyphDisplay
export OLBuildText
export OLBuildDisplayControl
export OLBuildPrimary
export OLBuildGadget
export OLBuildContent
export OLBuildUIDocumentControl
export OLBuildAppDocumentControl
export OLBuildDocument
export OLBuildFileSelector
export OLBuildBooleanGroup
export OLBuildItemGroup
export OLBuildDynamicList
export OLBuildItem
export OLBuildBoolean
export OLBuildValue

#
# exported routines to do specific UI stuff
#
export SpecGetTextKbdBindings
export SpecGetTextPointerImage
export SpecGetDisplayScheme
export SpecDrawTextCursor
export SpecGetDocControlOptions
export SpecGetWindowOptions
# the classes that come before OLBuildPenInputControl in motif.gp (and
# the one not in Motif), so that it has its SpecificUIRoutine number
export ToolAreaClass
export WindowListDialogClass
export OLFSDynamicListClass
skip 1
export OLBuildPenInputControl
# the classes of the pen input control's objects
export NotifyEnabledStateGenViewClass
export VisKeyboardClass
export VisCharTableClass
export VisHWRGridClass
export HWRGridContextTextClass

# the classes
export OLSystemClass
export OLScreenClass
export OLFieldClass
export OLApplicationClass
export OLCtrlClass
export OLWinClass
export OLMenuedWinClass
export OLBaseWinClass
export OLWindowListItemClass
export WindowListListClass
export OLAppTaskItemClass
export TaskBarListClass
export SysTrayInteractionClass
export TaskBarMenuClass
export OLGadgetAreaClass
export OLTitleGroupClass
export OLPopupWinClass
export OLDialogWinClass
export OLReplyBarClass
export OLMenuItemGroupClass
export OLButtonClass
export OLItemGroupClass
export OLItemClass
export OLCheckedItemClass
export OLMenuWinClass
export OLMenuButtonClass
export OLPopoutClass
export OLMenuBarClass
export OLWinIconClass
export OLWinGlyphDisplayClass
export OLDisplayGroupClass
export OLDisplayWinClass
export OLScrollbarClass
export OLPaneClass
export OLContentClass
export OLScrollListClass
export OLGlyphDisplayClass
export OLScrollableItemClass
export OLTextClass
export OLGadgetClass
export OLGadgetCompClass
export OLSpinGadgetClass
export OLValueClass
export OLSliderClass
export OLFileSelectorClass
