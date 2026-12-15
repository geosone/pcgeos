##############################################################################
#
# socket32.gp -- the socket library (socket.lib) in C (Port32/ABI.md): the
# parameters of socket.gp for gpgeode.  The 16-bit build keeps socket.gp.
# The entries keep the numbers of socket.gp: the register routines of the
# asm that have no C routine (SocketGetSocketOption, SocketSetSocketOption,
# DomainNameToIniCat, DomainNameDone) are skipped, the C routines have the
# native entries and the C stubs (SOCKETX) as a second entry (export x as
# y).  SocketRegister is first, always: a driver that does not check the
# protocol number calls it as Boolean SocketRegister(word operation,
# DriverRegs *).
#
##############################################################################
name socket.lib

type library, single

longname "Socket Library"
tokenchars "SCKT"
tokenid 0

library geos
library ui
library netutils
library ansic

entry SocketEntry

nosort

export SocketRegister

export SocketCreate
export SocketBind
export SocketBindInDomain
skip 2
export SocketConnect
export SocketListen
export SocketCheckListen
export SocketAccept
export SocketGetPeerName
export SocketGetSocketName
export SocketSend
export SocketRecv
export SocketCloseSend
export SocketClose
export SocketCloseDomainMedium
export SocketCheckReady
export SocketInterrupt

export SocketAddLoadOnMsg
export SocketAddLoadOnMsgInDomain
export SocketRemoveLoadOnMsg
export SocketRemoveLoadOnMsgInDomain

export SocketGetDomains
export SocketGetDomainMedia
export SocketGetAddressMedium
export SocketGetAddressController
export SocketGetAddressSize
export SocketCheckMediumConnection
export SocketResolve
export SocketCreateResolvedAddress

export ECCheckSocket
skip 2

#
# C stubs
#
export SocketCreate as SOCKETCREATE
export SocketBind as SOCKETBIND
export SocketBindInDomain as SOCKETBINDINDOMAIN
export SocketListen as SOCKETLISTEN
export SocketAddLoadOnMsg as SOCKETADDLOADONMSG
export SocketAddLoadOnMsgInDomain as SOCKETADDLOADONMSGINDOMAIN
export SocketRemoveLoadOnMsg as SOCKETREMOVELOADONMSG
export SocketRemoveLoadOnMsgInDomain as SOCKETREMOVELOADONMSGINDOMAIN
export SocketConnect as SOCKETCONNECT
export SocketCheckListen as SOCKETCHECKLISTEN
export SocketAccept as SOCKETACCEPT
export SocketGetPeerName as SOCKETGETPEERNAME
export SocketGetSocketName as SOCKETGETSOCKETNAME
export SocketSend as SOCKETSEND
export SocketRecv as SOCKETRECV
export SocketCloseSend as SOCKETCLOSESEND
export SocketClose as SOCKETCLOSE
export SocketCloseDomainMedium as SOCKETCLOSEDOMAINMEDIUM
export SocketCheckReady as SOCKETCHECKREADY
export SocketGetDomains as SOCKETGETDOMAINS
export SocketGetDomainMedia as SOCKETGETDOMAINMEDIA
export SocketGetAddressMedium as SOCKETGETADDRESSMEDIUM
export SocketGetAddressController as SOCKETGETADDRESSCONTROLLER
export SocketResolve as SOCKETRESOLVE
export SocketGetAddressSize as SOCKETGETADDRESSSIZE
export SocketCreateResolvedAddress as SOCKETCREATERESOLVEDADDRESS
export SocketCheckMediumConnection as SOCKETCHECKMEDIUMCONNECTION
export SocketInterrupt as SOCKETINTERRUPT

# incminor
export SocketGetIntSocketOption as SOCKETGETINTSOCKETOPTION
export SocketSetIntSocketOption as SOCKETSETINTSOCKETOPTION

# incminor
export SocketOpenDomainMedium
export SocketInterruptResolve
export SocketOpenDomainMedium as SOCKETOPENDOMAINMEDIUM
export SocketInterruptResolve as SOCKETINTERRUPTRESOLVE

# incminor
export SocketGetMediumAddress
export SocketGetMediumAddress as SOCKETGETMEDIUMADDRESS

# incminor
export SocketReset
export SocketReset as SOCKETRESET

# incminor
export SocketSetMediumBusy
export SocketSetMediumBusy as SOCKETSETMEDIUMBUSY

# incminor
export SocketResolveLinkLevelAddress
export SocketResolveLinkLevelAddress as SOCKETRESOLVELINKLEVELADDRESS
