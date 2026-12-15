# Thinker Pro (thinker.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(thinker TREE "WORLD/Extras" GP thinker.gp
           GOC appui.goc document.goc password.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
