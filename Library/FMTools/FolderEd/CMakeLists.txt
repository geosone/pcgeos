# The folder icon editor tool of GeoManager (foldered.geo, "Edit Folder
# Icon"), C (goc) as in the 16-bit build.  foldered32.gp has the
# parameters; the 16-bit build keeps foldered.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(foldered TREE SYSTEM/FILEMGR GP foldered32.gp
           GOC foldered.goc fedui.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/foldered.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/fedui.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
