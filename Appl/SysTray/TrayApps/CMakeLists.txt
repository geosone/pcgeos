# TrayApps (trayapps.app) in C, beside the goc source: the process that puts
# a tray interaction with the triggers of the folder TRAYAPPS into the
# express menu (system tray).  trayapps32.gp has the parameters; the
# 16-bit build keeps trayapps.gp.  Port32/ABI.md 13fc.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

set(cd ${CMAKE_CURRENT_SOURCE_DIR})
geos_geode(trayapps TREE WORLD GP trayapps32.gp
           GOC ${cd}/trayapps.goc
           GOC_DEPENDS ${cd}/appicon.goh
           INCLUDES ${cd})
