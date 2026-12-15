# The screen saver "Spotlight" (spotlight.geo, SYSTEM/SAVERS) in C: spotlight.goc beside
# spotlight.asm, the application object of spotlight.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(spotlightObjs ${CMAKE_CURRENT_SOURCE_DIR}/spotlight.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/spotlightInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(spotligh FILE spotligh TREE SYSTEM/SAVERS GP spotlight32.gp REV spotlight.rev
           GOC spotlight.goc ${spotlightObjs_UI_GOC}
           GOC_DEPENDS ${spotlightObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/spotlightInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${spotlightObjs_UI_DIR})

add_subdirectory(SpotlightPref)
