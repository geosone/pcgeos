# The socket library (socket.geo) in C, beside the asm: one C file for each
# asm file (Manager, Misc, Control, Link, Load, Packet, Strategy,
# Connection, Api, CApi, Error).  socketInt.goh has what the files share,
# CInclude/socket.goh the API, CInclude/Internal/socketDr.h the interface
# to the drivers.  socket32.gp has the parameters; the 16-bit build keeps
# socket.gp.  Stage 1: datagram sockets over the loopback driver (see
# the header of each file for what follows).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(sk ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(socket TREE SYSTEM GP socket32.gp REV socket.rev
           GOC ${sk}/socketManager.goc ${sk}/socketMisc.goc
               ${sk}/socketControl.goc ${sk}/socketLink.goc
               ${sk}/socketLoad.goc ${sk}/socketPacket.goc
               ${sk}/socketStrategy.goc ${sk}/socketConnection.goc
               ${sk}/socketApi.goc ${sk}/socketCApi.goc
               ${sk}/socketError.goc
           GOC_DEPENDS ${sk}/socketInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/socket.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/Internal/socketDr.h
                       ${PROJECT_SOURCE_DIR}/Library/NetUtils/netutils32.h
           INCLUDES ${sk} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
