# The screen saver "Rotate" (rotate.geo, SYSTEM/SAVERS) in C: rotate.goc beside
# rotate.asm, the application object of rotate.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(rotateObjs ${CMAKE_CURRENT_SOURCE_DIR}/rotate.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/rotateInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(rotate TREE SYSTEM/SAVERS GP rotate32.gp REV rotate.rev
           GOC rotate.goc ${rotateObjs_UI_GOC}
           GOC_DEPENDS ${rotateObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/rotateInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${rotateObjs_UI_DIR})

