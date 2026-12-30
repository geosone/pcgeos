# The IrCOMM driver (ircomm.geo) in C, beside the asm: a serial port over
# IrDA, IrCOMM on TinyTP (Port32/ABI.md 13ii).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(D ${CMAKE_CURRENT_SOURCE_DIR})
# protocol: IRCOMM_PROTO (ircommDr.def) is SERIAL_PROTO; 4.5 as serial.geo
geos_geode(ircomm TREE SYSTEM
           ${D}/IrCOMM/ircommMain.c
           ${D}/IrCOMM/ircommUtils.c
           ${D}/IrCOMM/ircommCallback.c
           ${D}/IrCOMM/ircommManager.c
           ${D}/PortEmulator/portemulatorMain.c
           ${D}/PortEmulator/portemulatorOpen.c
           ${D}/PortEmulator/portemulatorTransmit.c
           ${D}/PortEmulator/portemulatorClose.c
           ${D}/PortEmulator/portemulatorUtils.c
           ${D}/PortEmulator/portemulatorManager.c
           GP ircomm32.gp PROTOCOL 4.5
           INCLUDES ${D} ${PROJECT_SOURCE_DIR}/Library/NetUtils
                    ${PROJECT_SOURCE_DIR}/CInclude/Internal)
