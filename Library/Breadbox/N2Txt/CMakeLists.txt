# n2txt.lib (Breadbox) on Port32: the C of the 16-bit build; n2txt32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(n2txt TREE SYSTEM GP n2txt32.gp GOC n2txt.goc ckp_strs.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
