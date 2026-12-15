# The loopback socket driver (loopback.geo) in C, beside the asm: the
# strategy and the datagrams (loopback.c), the connections (loopbackUtil.c,
# none yet), the driver table (loopbackManager.c).  loopback32.gp has the
# parameters; the 16-bit build keeps loopback.gp.  The address controller
# and the preference controller (loopbackAddrCtrl, loopbackPrefCtrl,
# loopback.ui) follow with the UI of the socket drivers.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(loopback TREE SYSTEM/SOCKET loopback.c loopbackUtil.c
           loopbackManager.c GP loopback32.gp PROTOCOL 7.2
           INCLUDES ${PROJECT_SOURCE_DIR}/Library/NetUtils)
