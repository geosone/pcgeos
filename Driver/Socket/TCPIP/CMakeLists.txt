# The TCP/IP socket driver (tcpip.drvr) in C, beside the asm: the driver
# interface (tcpipEntry.c), the links (tcpipLink.goc), the sockets towards
# the library (tcpipSocket.c), the C stubs (tcpipUtils.c), the thread's
# messages (tcpipProc.c), the address parsing (tcpipAddrCtrl.goc), DHCP
# (tcpipDhcp.goc) and the driver table (tcpipManager.c); the protocols are
# the original C files (ip, udp, icmp, raw IP) with GEOS_PORT32 sections.
# tcpip32.gp has the parameters; the 16-bit build keeps tcpip.gp.
# Stages 1 and 2: IP, UDP, ICMP, raw IP and TCP (tcpInput.c, tcpOutput.c,
# tcpUtils.c, the connections in tcpipSocket.c); DHCP and the address
# controller follow.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(tc ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(tcpipUI ${tc}/tcpipAddrCtrl.ui
         PROLOG ${tc}/tcpipUIClasses.goh
         INCLUDES ${tc}
         DEFINITIONS MAX_IP_ADDR_STRING_LENGTH=255
         RESOURCES IPAddrCtrlUI CHUNKS AddrTextFilter)
geos_geode(tcpip TREE SYSTEM/SOCKET
           tcpipEntry.c tcpipSocket.c tcpipUtils.c tcpipProc.c
           tcpipManager.c
           ipInput.c ipOutput.c udp.c icmp.c rawIp.c
           tcpInput.c tcpOutput.c tcpUtils.c
           GP tcpip32.gp PROTOCOL 7.2
           GOC ${tc}/tcpipLink.goc ${tc}/tcpipDhcp.goc ${tc}/tcpipAddrCtrl.goc
               ${tcpipUI_UI_GOC}
           GOC_DEPENDS ${tc}/tcpipInt.h ${tc}/tcpipInt.goh ${tc}/tcpipUIClasses.goh
                       ${tcpipUI_UI_GOH}
           DEFINITIONS PROTO_CONFIG_ALLOWED STATIC_LINK_RESOLVER
                       MERGE_TCP_SEGMENTS
           OPTIONS -fno-strict-aliasing -Wno-unused-parameter
                   -Wno-unused-value -Wno-pointer-sign
           INCLUDES ${tc} ${tcpipUI_UI_DIR} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
