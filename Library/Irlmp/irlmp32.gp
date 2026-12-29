# The IrLMP library (irlmp.geo) in C, beside the asm.  irlmp32.gp has the
# parameters; the 16-bit build keeps irlmp.gp.  The exports are in the
# order of the entries tests call them by (Port32/ABI.md 13hz).
name irlmp.lib

type library, single

longname "IrLMP Library"
tokenchars "ILMP"
tokenid 0

library geos
library ui
library ansic
library netutils

entry IrlmpLibraryEntry

nosort

export IrdbOpenDatabase
export IrdbCloseDatabase
export IrdbCreateEntry
export IrdbDeleteEntry
export IrdbAddAttribute
# the routines of Utils that the other files of the library share, in the
# order the test calls them (not exported by the 16-bit library)
export UtilsInit
export UtilsExit
export UtilsAllocEndpointLocked
export UtilsGetEndpointLocked
export UtilsGetEndpointLockedExcl
export UtilsUnlockEndpoint
export UtilsFreeEndpoint
export UtilsTestEndpointBlock
export UtilsGetEndpointByLocalLsap
export UtilsGetEndpointByLsaps
export UtilsEndpointGetLsaps
export UtilsEndpointGetDestLsapID
export UtilsCreateSet
export UtilsDestroySet
export UtilsClearSet
export UtilsAddToSet
export UtilsRemoveFromSet
export UtilsEnumSet
export UtilsCountSet
export UtilsMemberpSet
export UtilsAllocPDUData
export UtilsMakeConnectPDU
export UtilsMakeDisconnectPDU
export UtilsMakeConnectConfirmPDU
export UtilsMakeDataPDU
export UtilsGetLsapsFromPDU
export UtilsGetOpCodeFromPDU
export UtilsGetParameterFromPDU
export UtilsSetRequestedQOS
export UtilsGetRequestedQOS
export UtilsGetQOS
export UtilsSetQOSParams
export UtilsAllocHugeLMemDataLocked
export IrlmpRegister
export IrlmpUnregister
export IrlmpDiscoverDevicesRequest
export IrlmpConnectRequest
export IrlmpConnectResponse
export IrlmpDisconnectRequest
export IrlmpStatusRequest
export IrlmpDataRequest
export IrlmpUDataRequest
export IrlmpGetPacketSize
export TTPRegister
export TTPUnregister
export TTPConnectRequest
export TTPConnectResponse
export TTPDataRequest
export TTPTxQueueGetFreeCount
export TTPDisconnectRequest
export TTPStatusRequest
export TTPAdvanceCredit
export IrlmpGetValueByClassRequest
export IrlmpDisconnectIas
