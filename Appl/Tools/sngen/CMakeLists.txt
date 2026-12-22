# Serial Number Generator (sngen.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc file
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(sngen TREE "WORLD/Extras" GP sngen.gp
           GOC sngen.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
