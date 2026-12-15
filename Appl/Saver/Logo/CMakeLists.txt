# The screen saver "Logo" (logo.geo, SYSTEM/SAVERS) in C: logo.goc beside
# logo.asm, the application object of logo.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(logoObjs ${CMAKE_CURRENT_SOURCE_DIR}/logo.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/logoInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(logosavr TREE SYSTEM/SAVERS GP logo32.gp REV logo.rev
           GOC logo.goc ${logoObjs_UI_GOC}
           GOC_DEPENDS ${logoObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/logoInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${logoObjs_UI_DIR})

