##############################################################################
#
# net32.gp -- the net library (net.lib) in C (Port32/ABI.md 13fx): the
# parameters of net.gp for gpgeode.  The 16-bit build keeps net.gp.
#
# The entries are the C entries of net.h and Internal/netDrv.h, in the
# order of net.gp (without the execute-in-place names).  NetObjMessage,
# NetCreateHECB and NetUnpackHugeECBAndDispatchLocalMessage (the IPX/SPX
# packets of a NetWare driver) are not in the port.
#
##############################################################################
name net.lib

type	library, single

entry NetLibraryEntry

library geos
# (Port32: the C library of the port; ABI.md section 13bf)
library ansic

longname	"Net Library"
tokenchars	"NTLB"
tokenid		0

nosort

#
# Driver Init/Registeration
#
# the entry numbers of net.gp with GP_FULL_EXECUTE_IN_PLACE (Preflo and
# the Saver count them): the XIP names are the same routines
export	NetRegisterDomain as NetRegisterDomainXIP
export	NetUnregisterDomain as NetUnregisterDomainXIP
export	NetRegisterDomain
export	NetUnregisterDomain

#
# User information
#
export	NetGetConnectionNumber
export	NetUserGetLoginName
export	NetUserGetFullName
export	NetUserCheckIfInGroup
export	NetEnumConnectedUsers
export	NetEnumUsers

# the NetWare packets: not ported, they fail
export	NetObjMessage


export	NetOpenSem
export	NetPSem
export	NetVSem
export	NetCloseSem
export	NetVAllSem
export	NetInfoSem

#
# Entry points for network drivers ONLY
#
export	NetCreateHECB
export	NetUnpackHugeECBAndDispatchLocalMessage
export	NetEnumCallback

#
# Connection / User info
#
export	NetGetDefaultConnectionID
export	NetVerifyUserPassword
export	NetGetServerNameTable
export 	NetGetConnectionIDTable
export	NetScanForServer
export 	NetServerAttach
export 	NetServerLogin
export 	NetServerLogout
export 	NetServerChangeUserPassword
export 	NetServerVerifyUserPassword
export 	NetServerGetNetAddr
export 	NetServerGetWSNetAddr
export 	NetMapDrive

#
# Entry points for messaging
#
export  NetMsgOpenPort
export  NetMsgClosePort
export  NetMsgCreateSocket
export  NetMsgDestroySocket
export  NetMsgSendBuffer
export  NetMsgSetTimeOut

#
# Entry points for printing
#
export  NetPrintEnumPrintQueues
export	NetPrintStartCapture
export	NetPrintEndCapture
export	NetPrintCancelCapture
export	NetPrintFlushCapture
export	NetPrintGetCaptureQueue

#
# Text messaging API
#
export	NetTextMessageSend
export	NetTextMessagePoll

#
# Network object API
#
export	NetObjectReadPropertyValue
export	NetObjectEnumProperties

#
# New entry points
#
export	NetGetVolumeName
export	NetPrintGetBanner
export	NetPrintSetBanner
export	NetPrintSetBannerStatus
export	NetPrintGetBannerStatus
export	NetPrintGetTimeout
export	NetPrintSetTimeout
export	NetUnmapDrive
export	NetGetDriveCurrentPath
export	NetGetStationAddress
