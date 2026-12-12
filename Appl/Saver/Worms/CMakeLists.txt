# The screen saver "Worms" (worms.geo, SYSTEM/SAVERS) in C: worms.goc
# beside worms.asm, the application object of worms.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(wormsObjs ${CMAKE_CURRENT_SOURCE_DIR}/worms.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/wormsInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(worms TREE SYSTEM/SAVERS GP worms32.gp REV worms.rev
           GOC worms.goc ${wormsObjs_UI_GOC}
           GOC_DEPENDS ${wormsObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/wormsInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${wormsObjs_UI_DIR})

add_subdirectory(WormsPref)
