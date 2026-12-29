# The IRLAP socket driver (irlap.drvr) in C, beside the asm.  Stage 1 (Port32/
# ABI.md 13ig): the wire layer (irlapUtil.c: FCS, escapes, frame writer and
# reader, the random numbers), the event tables (irlapTables.c) and the event
# dispatch (irlapEvent.c); the strategy has a control hook for a test
# (irlapEntry.c).  Not yet: the state machine's actions, the serial driver,
# the socket driver functions, the address controller and preferences.
# irlap32.gp has the parameters; the 16-bit build keeps irlap.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(ir ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(irlap TREE SYSTEM/SOCKET
           irlapUtil.c irlapTables.c irlapEvent.c irlapNegotiate.c irlapMachine.c irlapDiscovery.c irlapConnect.c irlapData.c irlapPXfer.c irlapSXfer.c irlapXchg.c irlapSniff.c irlapPort.c irlapSerial.c irlapNative.c irlapSocket.c irlapInitExit.c irlapEntry.c
           GP irlap32.gp PROTOCOL 7.2
           OPTIONS -std=gnu11 -fno-strict-aliasing -Wno-sign-compare
           INCLUDES ${ir})
