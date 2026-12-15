##############################################################################
#
# html4par32.gp -- the parameters of html4par.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps html4par.gp.
#
##############################################################################

name       html4par.lib
longname   "HTML 4 Parse Library"
tokenchars "HTML"
tokenid    16431

type       library, single

library    geos
library    ui
library    ansic
library    extgraph

library text





export ParseHTMLFile
export ParsePlainFile
export ParseAnyFile
export ToolsParseDiskOrStandardPath
export ToolsParseURL
export ToolsMakeURL
export ToolsResolvePathname
export ToolsResolveRelativeURL
export ToolsMakeURLAbsolute
export ToolsStringSectionFindKey
export ToolsFormatMessage
export xstrncpy
export HTMLTextClass
export ToolsFindExtension
export ToolsNormalizeURL
export CreateHTMLFile

export NamePoolCreate
export NamePoolFree
export NamePoolTokenizeLen
export NamePoolUseToken
export NamePoolReleaseToken
export NamePoolTestEqual
export NamePoolCopy
export NamePoolDestroyIfDynamic
export NamePoolVMSave
export NamePoolTokenizeFromVM

export NameAssocCreate
export NameAssocFree
export NameAssocAssociate
export NameAssocFindAssociation

export VMLockChainifiedLMemBlock
export VMUnlockChainifiedLMemBlock

export DebugDialogPrintf

export FormElementSelectListClass
export ProgressDialogCreate
export ProgressDialogClass
export ProgressIndicatorClass

export CopyArrayWithTokens
export FreeArrayNameTokens

export SysNotifyWithData
export GetNthFromList
export NamePoolTestEqualI
export NamePoolIsTokenValid

export NamePoolTokenizeFromPool

export NamePoolConcatStr

export LMemDup

export NamePoolVMLoad

resource   StyleResource   lmem read-only shared
resource   EntityResource  lmem read-only shared
resource   ColorResource   lmem read-only shared
resource   PointerResource lmem read-only shared
resource   FormButtonResource lmem read-only shared

resource   FormElementTextEntryResource object

export NamePoolFind

export InPlaceTextEntryClass

resource   FormElementSelectListPopupResource ui-object
export FormElementSelectPopupListClass

export FormStringCreate
export FormStringAppend
export FormStringConvertAndAppend
export FormStringDerefData

resource   FormElementTextAreaEntryResource object
export InPlaceTextAreaEntryClass

export FreeHTMLTransferItem

export NamePoolVMUnload

export NamePoolStrLength

incminor

export NamePoolInitializeDynamic
export NamePoolIsDynamic
export NamePoolResizeDynamic


export ParseAbort

incminor

export HTMLTranslateColor

incminor

export HTMLTranslateCharNum
export HTMLTranslateChar

export NamePoolTokenizeLenDOS

incminor

resource   FormStringCallbackMultiStrings lmem read-only shared
incminor   HTMLImageSources
export ParseAnyFileWithImageSources
