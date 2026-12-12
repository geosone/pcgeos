# The screen saver "Ticker Tape" (tickertape.geo, SYSTEM/SAVERS) in C: tickertape.goc beside
# tickertape.asm, the application object of tickertape.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(tickertapeObjs ${CMAKE_CURRENT_SOURCE_DIR}/tickertape.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/tickertapeInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(tickerta TREE SYSTEM/SAVERS GP tickertape32.gp REV tickertape.rev
           GOC tickertape.goc ${tickertapeObjs_UI_GOC}
           GOC_DEPENDS ${tickertapeObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tickertapeInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${tickertapeObjs_UI_DIR})

add_subdirectory(TickertapePref)
