# The network utilities library (netutils.geo) in C, beside the asm:
# HugeLMem (hugelmem), the queues (queue), the random numbers (random),
# SocketAddressControlClass (address) and the entry (netutilsManager).
# netutils32.h is the interface for the C code of the socket library and
# the drivers.  netutils32.gp has the parameters; the 16-bit build keeps
# netutils.gp.  The EC checks of hugelmemEC.asm and queueEC.asm and the
# register entries of hugelmemC.asm are not needed in C.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(nu ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(netutils TREE SYSTEM GP netutils32.gp REV netutils.rev
           GOC ${nu}/netutilsManager.goc ${nu}/hugelmem.goc ${nu}/queue.goc
               ${nu}/random.goc ${nu}/address.goc
           GOC_DEPENDS ${nu}/netutils32.h ${nu}/hugelmemInt.h
                       ${PROJECT_SOURCE_DIR}/CInclude/sac.goh
           INCLUDES ${nu})
