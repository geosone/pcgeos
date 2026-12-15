##############################################################################
#
# ibms32.gp -- the parameters of ibms.gp for gpgeode (Port32/ABI.md): the exports
# have their C names. The 16-bit build keeps ibms.gp.
#
##############################################################################
name ibms.lib
longname "Index Based Memory Library"
type    library, single
tokenchars "None"
tokenid 16431
library geos
library ansic

export IBMSCreate
export IBMSOpen
export IBMSClose
export IBMSSave
export IBMSDestroy
export IBMSAlloc
export IBMSFree
export IBMSLock
export IBMSUnlock
export IBMSDirty
export IBMSGetMap
export IBMSSetMap
export IBMSResize
export IBDLLCreate
export IBDLLDestroy
export IBDLLInsert
export IBDLLItemDelete
export IBDLLGetItem
export IBDLLGetCount
export IBDLLItemGetData
export IBDLLItemSetData
export IBDLLItemGetFlags
export IBDLLItemSetFlags
export IBDLLGetHeaderData
export IBDLLSetHeaderData
export IBDLLItemGetPrevious
export IBDLLItemGetNext
export IBTreeFolderCreate
export IBTreeFolderDestroy
export IBTreeFolderInsertData
export IBTreeFolderInsertFolder
export IBTreeEntryDelete
export IBTreeFolderGetEntry
export IBTreeFolderGetCount
export IBTreeFolderGetParent
export IBTreeEntryGetData
export IBTreeEntrySetData
export IBTreeEntryGetFlags
export IBTreeEntrySetFlags
export IBTreeEntryGetPrevious
export IBTreeEntryGetNext
export IBTreeEntryGetFolder
export IBTreeEntryMoveTo
