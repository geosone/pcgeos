# easyarr.lib (Meyer K.) on Port32; easyarr32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(easyarr TREE SYSTEM GP easyarr32.gp GOC easyarr.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
