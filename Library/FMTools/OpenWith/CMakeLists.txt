# The "Open DOS file using" tool of GeoManager (openwith.geo), C (goc)
# as in the 16-bit build.  openwith32.gp has the parameters; the 16-bit
# build keeps openwith.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(openwith TREE SYSTEM/FILEMGR GP openwith32.gp
           GOC openwith.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/openwith.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
