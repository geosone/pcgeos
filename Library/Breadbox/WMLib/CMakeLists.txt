# The word matcher library (wmlib.lib, Breadbox): the C of the 16-bit build; wmlib32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(wmlib TREE SYSTEM  GP wmlib32.gp GOC wmlib.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
