# Teacher's Lounge (tlounge.app, Breadbox): IRC client, plain goc of the
# 16-bit build (no asm).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(tlounge TREE "WORLD/Extras" GP TLOUNGE.GP
           GOC MROOM.GOC TXT_STRS.GOC
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_tlounge geode_socket geode_accpnt)
