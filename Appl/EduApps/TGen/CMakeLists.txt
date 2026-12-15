# Test Generator (tgen.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(tgen TREE "WORLD/Extras" GP tgen.gp
           GOC Document.goc Export.goc Fnctns.goc genr8.goc grade.goc Import.goc process.goc strings.goc talink.goc tgen_ui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_tgen geode_basicdb geode_treplib)
