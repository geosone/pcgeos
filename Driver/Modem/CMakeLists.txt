# The modem driver (modem.geo) in C, beside the asm: the Hayes dialer and
# response parser over the serial driver (Port32/ABI.md 13do).  The driver
# is built with VIRTUAL_SERIAL as local.mk (the GSM responses).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(mp ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(modem TREE SYSTEM
           GP modem32.gp PROTOCOL 4.3
           GOC ${mp}/modemStrategy.goc ${mp}/modemAdmin.goc
               ${mp}/modemSend.goc ${mp}/modemParse.goc ${mp}/modemEC.goc
           GOC_DEPENDS ${mp}/modem.goh
           OPTIONS -Wno-unused-parameter
           INCLUDES ${mp} ${PROJECT_SOURCE_DIR}/CInclude/Internal)
