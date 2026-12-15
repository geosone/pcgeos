# File Finder
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ffinder TREE "WORLD/Extras" GP FFinder.gp GOC FFinder.goc FFProcess.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
