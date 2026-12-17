# The Internet message library (inetmsg.lib, Breadbox): the automatic decoder
# (ADL), the attachment encoder (AEL) and the message composer class, the C of
# the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(_d ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(inetmsg TREE SYSTEM GP inetmsg32.gp
           GOC ADL/adlMain.goc AEL/ael.goc UIClass/MsgCompC.goc
           INCLUDES ${_d}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
