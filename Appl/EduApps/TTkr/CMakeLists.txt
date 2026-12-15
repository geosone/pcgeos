# Test Taker (ttkr.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ttkr TREE "WORLD/Extras" GP ttkr.gp
           GOC Document.goc Fnctns.goc process.goc strings.goc ttkr_ui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_ttkr geode_basicdb)
