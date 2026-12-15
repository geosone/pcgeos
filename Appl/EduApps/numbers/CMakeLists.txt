# Kids' Numbers (numbers.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(numbers TREE "WORLD/Extras" GP numbers.gp
           GOC Content.goc DOCUMENT.goc Main.goc PASSWORD.goc Peditor.goc Process.goc SCREEN.goc sounds.goc Vis.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
