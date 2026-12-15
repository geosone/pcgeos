# ps2pdf.lib (Breadbox) on Port32: the C of the 16-bit build; ps2pdf32.gp has the exports under their C names.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(ps2pdf TREE SYSTEM GP ps2pdf32.gp GOC ps2pdf.goc
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/CInclude/Ansi
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
