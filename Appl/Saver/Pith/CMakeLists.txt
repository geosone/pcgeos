# The screen saver "Pith" (pith.geo, SYSTEM/SAVERS) in C: pith.goc beside
# pith.asm, the application object of pith.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(pithObjs ${CMAKE_CURRENT_SOURCE_DIR}/pith.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/pithUIClasses.goh
         CHUNKS ParaAttrElements
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(pith TREE SYSTEM/SAVERS GP pith32.gp REV pith.rev
           GOC pith.goc pithMessage.goc ${pithObjs_UI_GOC}
           GOC_DEPENDS ${pithObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/pithInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${pithObjs_UI_DIR})

add_subdirectory(PithPref)
