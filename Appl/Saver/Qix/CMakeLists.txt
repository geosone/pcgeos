# The screen saver "Qix" (qix.geo, SYSTEM/SAVERS) in C: qix.goc beside
# qix.asm, the application object of qix.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(qixObjs ${CMAKE_CURRENT_SOURCE_DIR}/qix.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/qixInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(qix TREE SYSTEM/SAVERS GP qix32.gp REV qix.rev
           GOC qix.goc ${qixObjs_UI_GOC}
           GOC_DEPENDS ${qixObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/qixInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${qixObjs_UI_DIR})

add_subdirectory(QixPref)
