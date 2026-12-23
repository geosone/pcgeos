# The system tray applications (Appl/SysTray): TrayApps (trayapps.app),
# SysTray Clock (sclock.app).
# Port32/ABI.md 13fc.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()
add_subdirectory(TrayApps)
add_subdirectory(SClock)
