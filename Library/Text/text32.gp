##############################################################################
#
# PROJECT:	PC GEOS (Port32)
# MODULE:	Text library
# FILE:		text32.gp
#
# DESCRIPTION:	The parameters of text.geo in C (Port32).  The 16-bit
#		build keeps text.gp.  Port32 imports by name, so the
#		exports here grow with the port, in the order of text.gp.
#
##############################################################################
name text.lib
type	library, single
library	geos
library	ui
library	styles
library	ruler
library	color
entry	TextLibraryEntry
longname	"Text Library"
tokenchars	"TEXL"
tokenid		0

resource TextTransStrings lmem read-only shared
resource TextStyleStrings lmem read-only shared
resource UndoStrings lmem read-only shared
resource TextTypeStrings lmem read-only shared
resource TextStyleSheetControlUI ui-object read-only shared
resource TextStyleControlUI ui-object read-only shared
resource TextStyleControlToolboxUI ui-object read-only shared
resource FontAttrControlUI ui-object read-only shared
resource JustificationControlUI ui-object read-only shared
resource JustificationControlToolboxUI ui-object read-only shared
resource ParaSpacingControlUI ui-object read-only shared
resource LineSpacingControlUI ui-object read-only shared
resource LineSpacingControlToolboxUI ui-object read-only shared
resource DefaultTabsControlUI ui-object read-only shared
resource MarginControlUI ui-object read-only shared
resource ParaAttrControlUI ui-object read-only shared
resource DropCapControlUI ui-object read-only shared
resource HyphenationControlUI ui-object read-only shared
resource HyphenationControlToolboxUI ui-object read-only shared
resource PointSizeControlUI ui-object read-only shared
resource PointSizeControlToolboxUI ui-object read-only shared
resource FontControlUI ui-object read-only shared
resource FontControlToolboxUI ui-object read-only shared
resource BorderControlUI ui-object read-only shared
resource TextCountControlUI ui-object read-only shared
resource TabControlUI ui-object read-only shared
resource AppTCMonikerResource lmem read-only shared
resource AppTMMonikerResource lmem read-only shared
resource AppTCGAMonikerResource lmem read-only shared
resource ControlStrings lmem read-only shared
resource TextRulerControlUI ui-object read-only shared
resource TextHelpControlUI ui-object read-only shared
resource SearchReplaceControlUI ui-object read-only shared
resource SearchReplaceControlToolboxUI ui-object read-only shared
resource SearchReplaceStrings lmem read-only shared
resource RulerBitmapUI lmem read-only shared

export VisTextClass
export TextAllocClipboardObject
export TextFinishWithClipboardObject
export VisLargeTextClass
export VTFClearSmartQuotes
export TextRulerClass
export MsgVisTextLoadStyleSheetParams
export TextStyleSheetControlClass
export TextStyleControlClass
export FontAttrControlClass
export JustificationControlClass
export ParaSpacingControlClass
export LineSpacingControlClass
export DefaultTabsControlClass
export MarginControlClass
export ParaAttrControlClass
export DropCapControlClass
export HyphenationControlClass
export PointSizeControlClass
export FontControlClass
export BorderControlClass
export TextRulerControlClass
export TextCountControlClass
export VisTextFormatNumber
export VisTextGraphicCompressGraphic
export TabControlClass
export CharFGColorControlClass
export CharBGColorControlClass
export ParaBGColorControlClass
export BorderColorControlClass
export TextHelpControlClass
export TextSearchInString
export TextSearchInHugeArray
export SearchReplaceControlClass
export TextSetSpellLibrary
export TextSetHyphenationCall
export NoGraphicsTextClass
# the defaults of the text attributes, for the convert library
export TextMapDefaultCharAttr
export TextMapDefaultParaAttr
