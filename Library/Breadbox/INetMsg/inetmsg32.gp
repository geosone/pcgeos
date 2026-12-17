# inetmsg32.gp -- the parameters of inetmsg.gp for gpgeode (Port32/ABI.md): the
# exports have their C names. The 16-bit build keeps inetmsg.gp.

name inetmsg.lib

longname "Internet Message Library"

tokenchars "INML"
tokenid 16431

type library, single, c-api

library geos
library ui
library ansic
library extui

resource StringResource data read-only shared discardable
resource MessageComposerUI ui-object read-only shared

export ADCreate
export ADPutLine
export ADGetVar
export ADDestroy

export MessageComposerClass

export AELProcessData
export AELCreateSession
export AELDestroySession
export AELRecycleDataBlocks
