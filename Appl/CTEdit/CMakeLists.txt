# CText file editor
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ctedit TREE "WORLD/Extras" GP ctedit.gp GOC ctedit.goc cteditui.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
