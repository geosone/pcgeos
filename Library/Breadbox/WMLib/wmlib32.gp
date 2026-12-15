# Port32: the exports of wmlib.gp under their C names (the 16-bit build keeps wmlib.gp).
name wmlib.lib
longname "Word Matcher Library"
type    library, single, c-api
tokenchars "WMLb"
tokenid 16431
library geos
library ansic
library compress
entry WordMatcherCEntry
export WMAddWord
export WMDeleteWord
export WMRenameWord
export WMFindWord

incminor

export WMCreateNewDB
export WMAddWordToNewDBUnchecked
export WMFinishNewDB


