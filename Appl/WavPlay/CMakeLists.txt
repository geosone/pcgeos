# WAV player
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(wavplay TREE "WORLD/Extras" GP wavplay.gp GOC wavplay.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
