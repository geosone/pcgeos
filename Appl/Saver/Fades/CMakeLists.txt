# The screen saver "Fades & Wipes" (fades.geo, SYSTEM/SAVERS) in C: fades.goc beside
# fades.asm, the application object of fades.ui (uic -g).
if(NOT GEOS_BUILD_GEODES)
  return()
endif()

geos_uic(fadesObjs ${CMAKE_CURRENT_SOURCE_DIR}/fades.ui
         PROLOG ${CMAKE_CURRENT_SOURCE_DIR}/fadesInt.goh
         INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})

geos_geode(fades TREE SYSTEM/SAVERS GP fades32.gp REV fades.rev
           GOC fades.goc ${fadesObjs_UI_GOC}
           GOC_DEPENDS ${fadesObjs_UI_GOH}
                       ${CMAKE_CURRENT_SOURCE_DIR}/fadesInt.goh
                       ${PROJECT_SOURCE_DIR}/CInclude/saver.goh
           INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${fadesObjs_UI_DIR})

add_subdirectory(FadesPref)
