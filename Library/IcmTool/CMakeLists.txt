# The IconEd tool library (icmtool.geo, RabeSoft): the classes of the
# icon editor's dialogs, the palette helpers and the writing of an icon as
# source code.  icmtool32.gp has the parameters (the entries have the C
# names there); the 16-bit build keeps icmtool.gp.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_geode(icmtool TREE SYSTEM GP icmtool32.gp REV icmtool.rev
           GOC Code/classes.goc Code/writeSourceCode.goc UI/libui.goc
           GOC_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/UI/libui.goh
                       ${CMAKE_CURRENT_SOURCE_DIR}/Code/lmacros.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/UI
                    ${CMAKE_CURRENT_SOURCE_DIR}/Code
           OPTIONS ${GEOS_OLD_GOC_OPTIONS})
