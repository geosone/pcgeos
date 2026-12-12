# The Blank screen saver (blank.geo, SYSTEM/SAVERS) in C: blank.goc beside
# blank.asm, the application object of blank.ui (uic -g); no options
# module.
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(blankObjs ${CMAKE_CURRENT_SOURCE_DIR}/blank.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/blankInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(blank TREE SYSTEM/SAVERS GP blank32.gp REV blank.rev
           GOC blank.goc ${blankObjs_UI_GOC}
           GOC_DEPENDS ${blankObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/blankInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${blankObjs_UI_DIR})
