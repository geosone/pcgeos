# The system tray applications (Appl/SysTray): TrayApps (trayapps.app).
# Port32/ABI.md 13fc.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
add_subdirectory(TrayApps)
