# plugcol.lib (Meyer K.): file manager tools (change attributes) on Port32; plugcol32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(plugcol TREE SYSTEM GP plugcol32.gp GOC plugcol.goc dirtree.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
if(TARGET geode_easyarr)
  add_dependencies(geode_plugcol geode_easyarr)
endif()
