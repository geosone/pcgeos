# The backup/restore library (bckrst.lib): the C of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(bckrst TREE SYSTEM  GP bckrst32.gp GOC backup.goc restor.goc utils.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
