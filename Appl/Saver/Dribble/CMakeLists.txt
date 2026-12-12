# The screen saver "Dribble" (dribble.geo, SYSTEM/SAVERS) in C: dribble.goc beside
# dribble.asm, the application object of dribble.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(dribbleObjs ${CMAKE_CURRENT_SOURCE_DIR}/dribble.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/dribbleInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(dribble TREE SYSTEM/SAVERS GP dribble32.gp REV dribble.rev
           GOC dribble.goc ${dribbleObjs_UI_GOC}
           GOC_DEPENDS ${dribbleObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/dribbleInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${dribbleObjs_UI_DIR})

add_subdirectory(DribblePref)
