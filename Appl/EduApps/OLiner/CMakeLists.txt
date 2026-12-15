# Outliner (oliner.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(oliner TREE "WORLD/Extras" GP oliner.gp
           GOC doc.goc ecall.goc find.goc functs.goc move.goc pprev.goc proc.goc strings.goc ui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_oliner geode_basicdb geode_treplib)
