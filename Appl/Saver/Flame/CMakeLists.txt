# The screen saver "Flame Fractal" (flame.geo, SYSTEM/SAVERS) in C: flame.goc beside
# flame.asm, the application object of flame.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(flameObjs ${CMAKE_CURRENT_SOURCE_DIR}/flame.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/flameInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(flame TREE SYSTEM/SAVERS GP flame32.gp REV flame.rev
           GOC flame.goc ${flameObjs_UI_GOC}
           GOC_DEPENDS ${flameObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/flameInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${flameObjs_UI_DIR})

add_subdirectory(FlamePref)
