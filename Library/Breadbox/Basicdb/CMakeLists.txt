# The basic database library (basicdb.lib, Breadbox): the C of the 16-bit build; patch.c is the C of patch.asm.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(basicdb TREE SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/patch.c GP basicdb32.gp GOC basicdb.goc dbclass.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
