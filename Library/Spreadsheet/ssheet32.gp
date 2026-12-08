#
# The spreadsheet library (ssheet.lib) in C, beside the asm (ssheet.gp
# for the 16-bit build).  The entries keep the numbers of ssheet.gp: the
# classes, then the routines.  The asm's register routines and their C
# stubs are one C routine each (CInclude/ssheet.goh): SpreadsheetInitFile
# is also exported as SPREADSHEETINITFILE; the C stubs SPREADSHEET... are
# the C routines Spreadsheet... ("export ... as").  The public style
# routines (SpreadsheetGetTokenByStyle & co., with the instance pointer)
# call the library's Style* routines.  The controllers' UI, the
# strings and the tool monikers come from UI/uiManager.ui (uic -g); the
# moniker resources are LMem blocks (the asm declared them ui-object).
# Port32/ABI.md 13bq.
#
name ssheet.lib
longname "Spreadsheet Library"
tokenchars "SSHT"
tokenid 0

type	library, single

library geos
library ui
library cell
library parse
library math
library ruler
library chart
library grobj
library text
library color
library ssmeta

nosort
resource PointerImages			lmem read-only shared
resource CutPasteStrings		lmem read-only shared
resource SearchStrings			lmem read-only shared
resource EditBarControlUI		object
resource EditBarControlToolUI		object
resource ControlStrings			lmem read-only shared
resource AppTCMonikerResource		lmem read-only shared
resource AppTMMonikerResource		lmem read-only shared
resource AppTCGAMonikerResource		lmem read-only shared
resource SSSortControlUI		object
resource SSSortControlToolboxUI		object
resource SSChooseFuncControlUI		object
resource StringsUI			lmem read-only shared
resource SSDefineNameControlUI		object
resource SSChooseNameControlUI		object
resource SSColumnWidthUI		object
resource SSRowHeightUI			object
resource SSEditUI			object
resource SSEditToolUI			object
resource SSHeaderUI			object
resource SSBorderUI			object
resource SSRecalcUI			object
resource SSRecalcToolUI			object
resource SSOptionsControlUI		object
resource SSNoteControlUI		object
resource SSFillUI			object
resource SSChartUI			object
resource SSChartToolUI			object

entry SpreadsheetEntry

export	SpreadsheetClass
export	SpreadsheetRulerClass
export	SSEditBarControlClass
export	EBCEditBarClass
export	SSSortControlClass
export	SSChooseFuncControlClass
export	SSDefineNameControlClass
export	SSChooseNameControlClass
export	SSColumnWidthControlClass
export	SSRowHeightControlClass
export	SSEditControlClass
export	SSHeaderFooterControlClass
export	SSBorderControlClass
export	SSBorderColorControlClass
export	SSRecalcControlClass
export	SSOptionsControlClass
export	SSNoteControlClass
export	SSFillControlClass
export	SSChartControlClass
export	SSDNTextClass

export	SpreadsheetInitFile
export	SpreadsheetCheckShortcut
export	SpreadsheetGetTokenByStyle
export	SpreadsheetDeleteStyleByToken
export	SpreadsheetGetStyleByToken
export	SpreadsheetGetAttrByToken
export	SpreadsheetInitFile as SPREADSHEETINITFILE
export	SpreadsheetParseNameToToken as SPREADSHEETPARSENAMETOTOKEN
export	SpreadsheetParseCreateCell as SPREADSHEETPARSECREATECELL
export	SpreadsheetParseEmptyCell as SPREADSHEETPARSEEMPTYCELL
export	SpreadsheetParseDerefCell as SPREADSHEETPARSEDEREFCELL
export	SpreadsheetNameTextFromToken as SPREADSHEETNAMETEXTFROMTOKEN
export	SpreadsheetNameTokenFromText as SPREADSHEETNAMETOKENFROMTEXT
export	SpreadsheetNameLockDefinition as SPREADSHEETNAMELOCKDEFINITION
export	SpreadsheetCellAddRemoveDeps as SPREADSHEETCELLADDREMOVEDEPS
export	SpreadsheetRecalcDependents as SPREADSHEETRECALCDEPENDENTS
export	SpreadsheetClearRange

incminor SSheetNewForRedwood
incminor
skip 1
incminor
skip 2
incminor ModifyNumFormat

incminor
