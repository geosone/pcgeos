# Crossword Maker (xwm.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(xwm TREE "WORLD/Extras" GP xwm.gp
           GOC export.goc import.goc process.goc xwmui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
