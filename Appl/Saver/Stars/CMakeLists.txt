# The screen saver "Stars" (stars.geo, SYSTEM/SAVERS) in C: stars.goc beside
# stars.asm, the application object of stars.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(starsObjs ${CMAKE_CURRENT_SOURCE_DIR}/stars.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/starsInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(stars TREE SYSTEM/SAVERS GP stars32.gp REV stars.rev
           GOC stars.goc ${starsObjs_UI_GOC}
           GOC_DEPENDS ${starsObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/starsInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${starsObjs_UI_DIR})

add_subdirectory(StarsPref)
