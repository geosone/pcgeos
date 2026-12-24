# The DHCP library (dhcp.geo) in C, beside the asm: one C file for each asm
# file (dhcpMain, dhcpUtils, dhcpManager); dhcpInt.goh has what they share
# (dhcpConstant.def).  dhcp32.gp has the parameters; the 16-bit build
# keeps dhcp.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(dh ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(dhcp TREE SYSTEM GP dhcp32.gp REV dhcp.rev
           GOC ${dh}/dhcpMain.goc ${dh}/dhcpUtils.goc ${dh}/dhcpManager.goc
           GOC_DEPENDS ${dh}/dhcpInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/socket.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/accpnt.goh
           INCLUDES ${dh} ${PROJECT_SOURCE_DIR}/Library/NetUtils)
