# The text report dialog library (treplib.lib, Breadbox): the C of the 16-bit build.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(treplib TREE SYSTEM  GP treplib.gp GOC trepcode.goc trepui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
