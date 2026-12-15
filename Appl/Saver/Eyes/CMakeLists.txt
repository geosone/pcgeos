# The screen saver "Eyes" (eyes.geo, SYSTEM/SAVERS) in C: eyes.goc beside
# eyes.asm, the application object of eyes.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(eyesObjs ${CMAKE_CURRENT_SOURCE_DIR}/eyes.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/eyesInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(eyes TREE SYSTEM/SAVERS GP eyes32.gp
           GOC eyes.goc ${eyesObjs_UI_GOC}
           GOC_DEPENDS ${eyesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/eyesInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${eyesObjs_UI_DIR})

add_subdirectory(EyesPref)
