# Outliner, the older variant (oliner.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(oliner_old TREE "WORLD/Extras" GP oliner.gp
           GOC doc.goc functs.goc proc.goc strings.goc tree.goc ui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
add_dependencies(geode_oliner_old geode_basicdb geode_extui)
