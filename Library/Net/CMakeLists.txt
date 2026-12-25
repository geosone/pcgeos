# The net library (net.geo) in C, beside the asm: the library's entry and
# the net drivers' domains (init.c), the call of the driver (netUtils.c),
# the user, server, semaphore, print, messaging, object and directory
# functions (one file for each asm file) and the enumerations (netEnum.c).
# CInclude/net.h and CInclude/Internal/netDrv.h are the API and the
# drivers' interface.  net32.gp has the parameters; the 16-bit build keeps
# net.gp.  hecb.asm and msg.asm (the NetWare packets of NetObjMessage) are
# not ported.  Port32/ABI.md 13fx.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(net TREE SYSTEM GP net32.gp
           net.c init.c netUtils.c netUserInfo.c netServer.c semaphore.c
           netPrint.c netMessaging.c netObject.c netDir.c netEnum.c netC.c
           netEC.c)
