# FirstRun
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(firstrun TREE "WORLD/Extras" GP firstrun.gp GOC firstrun.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
