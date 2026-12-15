# The Vault (pvault.app).
# Plain goc of the 16-bit build (no asm): the .gp as it is, the goc files
# through goc -cg.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(pvault TREE "WORLD/Extras" GP pvault32.gp
           GOC pvault.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           GOC_DEFINES DESKTOP_BUILD DEFINITIONS DESKTOP_BUILD
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
