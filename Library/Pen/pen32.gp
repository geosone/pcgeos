#
# The pen library (pen.lib) in C, beside the asm (pen.gp for the 16-bit
# build): the ink object, its controller and the ink object that pastes
# as a bitmap to drag, the ink database routines (File/).
#
name pen.lib

library geos
library ui
library text

type	library, single

longname	"Pen Support Library"
tokenchars	"PENL"
tokenid		0

resource Strings		lmem read-only shared
resource Cursors		lmem read-only shared
resource AppTCMonikerResource	lmem read-only shared
resource AppTMMonikerResource	lmem read-only shared
resource AppTCGAMonikerResource	lmem read-only shared
resource InkControlUI		ui-object read-only shared
resource InkControlToolboxUI	ui-object read-only shared
resource ControlStrings		lmem read-only shared

export InkClass
export InkControlClass

# the ink database (File/): the C functions under the names of the asm
# routines, in their order (pen.gp also exports the C stubs, INKDBINIT ...)
export InkDBInit
export InkDBGetHeadFolder
export InkFolderGetContents
export InkFolderCreateSubFolder
export InkFolderMove
export InkFolderDelete
export InkFolderGetNumChildren
export InkFolderDisplayChildInList
export InkNoteCreate
export InkNoteGetPages
export InkNoteSetTitle
export InkFolderSetTitle
export InkGetTitle
export InkGetParentFolder
export InkNoteSetKeywords
export InkNoteGetKeywords
export InkNoteDelete
export InkNoteMove
export InkNoteSetModificationDate
export InkNoteGetModificationDate
export InkNoteGetCreationDate
export InkNoteFindByTitle
export InkNoteFindByKeywords
export InkFolderDepthFirstTraverse
export InkSendTitleToTextObject
export InkNoteSetTitleFromTextObject
export InkFolderSetTitleFromTextObject
export InkNoteSetKeywordsFromTextObject
export InkNoteSendKeywordsToTextObject
export InkNoteLoadPage
export InkNoteSavePage
export InkNoteCreatePage
export InkFolderGetChildInfo
export InkDBGetDisplayInfo
export InkDBSetDisplayInfo
export InkFolderGetChildNumber
export InkNoteGetNumPages
export InkSetDocPageInfo
export InkGetDocPageInfo
export InkSetDocGString
export InkGetDocGString
export InkSetDocCustomGString
export InkGetDocCustomGString
export InkNoteSetNoteType
export InkNoteGetNoteType
export InkNoteCopyMoniker


export InkCompress
export InkDecompress
export InkMPClass
export InkGetBoundsInDigitizerCoords
export InkClipDigitizerCoordsInk
