# The IRLAP socket driver (irlap.drvr) in C, beside the asm.  Stage 1 (Port32/
# ABI.md 13ig): the wire layer (irlapUtil.c: FCS, escapes, frame writer and
# reader, the random numbers), the event tables (irlapTables.c) and the event
# dispatch (irlapEvent.c); the strategy has a control hook for a test
# (irlapEntry.c).  Not yet: the state machine's actions, the serial driver,
# the preferences.
# irlap32.gp has the parameters; the 16-bit build keeps irlap.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(ir ${CMAKE_CURRENT_SOURCE_DIR})
# the address controller: its box (irlapAddressControl.ui, the file the 16-bit
# build uses) as goc source, and the class (irlapAddrCtrl.goc)
geos_uic(irlapUI ${ir}/irlapAddressControl.ui
         PROLOG ${ir}/irlapUIClasses.goh
         INCLUDES ${ir}
         DEFINITIONS IRLAP_ADDRESS_LEN=16
         RESOURCES IrlapAddrCtrlUI)
geos_geode(irlap TREE SYSTEM/SOCKET
           irlapUtil.c irlapTables.c irlapEvent.c irlapNegotiate.c irlapMachine.c irlapDiscovery.c irlapConnect.c irlapData.c irlapPXfer.c irlapSXfer.c irlapXchg.c irlapSniff.c irlapPort.c irlapSerial.c irlapNative.c irlapSocket.c irlapInitExit.c irlapEntry.c
           GP irlap32.gp PROTOCOL 7.2
           GOC ${ir}/irlapAddrCtrl.goc ${irlapUI_UI_GOC}
           GOC_DEPENDS ${ir}/irlapAddrCtrl.goh ${ir}/irlapUIClasses.goh ${irlapUI_UI_GOH}
           OPTIONS -std=gnu11 -fno-strict-aliasing -Wno-sign-compare
           INCLUDES ${ir} ${irlapUI_UI_DIR} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
