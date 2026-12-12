# The screen saver "Circles" (circles.geo, SYSTEM/SAVERS) in C: circles.goc beside
# circles.asm, the application object of circles.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(circlesObjs ${CMAKE_CURRENT_SOURCE_DIR}/circles.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/circlesInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(circles TREE SYSTEM/SAVERS GP circles32.gp REV circles.rev
           GOC circles.goc ${circlesObjs_UI_GOC}
           GOC_DEPENDS ${circlesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/circlesInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${circlesObjs_UI_DIR})

add_subdirectory(CirclesPref)
