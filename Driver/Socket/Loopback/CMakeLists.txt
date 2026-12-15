# The loopback socket driver (loopback.geo) in C, beside the asm: the
# strategy and the datagrams (loopback.c), the connections (loopbackUtil.c),
# the driver table (loopbackManager.c) and the controllers of its UI: the
# address controller (loopbackAddrCtrl.goc, not handed out, as in the asm)
# and the preference controller (loopbackPrefCtrl.goc) with the boxes of
# loopback.ui (uic -g).  loopback32.gp has the parameters; the 16-bit
# build keeps loopback.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(lb ${CMAKE_CURRENT_SOURCE_DIR})
geos_uic(loopbackUI ${lb}/loopback.ui
         PROLOG ${lb}/loopbackUIClasses.goh
         INCLUDES ${lb}
         RESOURCES LoopbackUI)
geos_geode(loopback TREE SYSTEM/SOCKET loopback.c loopbackUtil.c
           loopbackManager.c GP loopback32.gp PROTOCOL 7.2
           GOC ${lb}/loopbackAddrCtrl.goc ${lb}/loopbackPrefCtrl.goc
               ${loopbackUI_UI_GOC}
           GOC_DEPENDS ${loopbackUI_UI_GOH} ${lb}/loopbackInt.goh
                       ${lb}/loopbackUIClasses.goh
           INCLUDES ${lb} ${loopbackUI_UI_DIR}
                    ${PROJECT_SOURCE_DIR}/Library/NetUtils)
