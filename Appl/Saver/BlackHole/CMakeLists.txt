# The screen saver "BlackHole" (blackhole.geo, SYSTEM/SAVERS) in C: blackhole.goc beside
# blackhole.asm, the application object of blackhole.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(blackholeObjs ${CMAKE_CURRENT_SOURCE_DIR}/blackhole.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/blackholeInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(blackhol TREE SYSTEM/SAVERS GP blackhole32.gp REV blackhole.rev
           GOC blackhole.goc ${blackholeObjs_UI_GOC}
           GOC_DEPENDS ${blackholeObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/blackholeInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${blackholeObjs_UI_DIR})

add_subdirectory(BlackHolePref)
