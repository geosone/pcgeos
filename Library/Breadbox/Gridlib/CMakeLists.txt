# The vis grid library (gridlib.lib, Breadbox): the C of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(gridlib TREE SYSTEM  GP gridlib.gp GOC gtdridc.goc vgric.goc vgridc.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
